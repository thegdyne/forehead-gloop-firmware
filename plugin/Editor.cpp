#include "Editor.h"
#include "Art.h"

using juce::Colour, juce::Point, juce::Rectangle, juce::Image;

namespace
{
const Colour white (0xfff4faff), soft (0xff9aa3ae), faint (0xff6b7480), amber (0xffffa21a), well (0xff101215), rim (0xff3a414b);
constexpr float left = 520, middle = 836;                         // the two columns of words in the trays
const Rectangle<float> nameplate { left - 6, 612, 280, 118 };     // which firmware is in. Click it for another

Image load (const char* data, int size) { return juce::ImageFileFormat::loadFrom (data, (size_t) size).convertedToFormat (Image::ARGB); }

// Any size to any other, each dot the true average of what it covers. JUCE's own drops detail when it goes down a long way.
Image fitted (const Image& from, Rectangle<int> part, int w, int h)
{
    struct Span { int first; std::vector<float> share; };
    const auto spans = [] (int in, int out) {
        std::vector<Span> all ((size_t) out);
        const double step = (double) in / out;
        for (int i = 0; i < out; ++i)
        {
            double a = i * step, b = a + step;
            if (step < 1) { a = std::floor ((i + .5) * step); b = a + 1; }
            auto& s = all[(size_t) i];
            s.first = (int) a;
            for (int k = s.first; k < in && k < b - 1e-9; ++k) s.share.push_back ((float) ((std::min (b, k + 1.) - std::max (a, (double) k)) / (b - a)));
        }
        return all;
    };
    const auto across = spans (part.getWidth(), w), down = spans (part.getHeight(), h);
    Image to (from.getFormat(), w, h, false);
    const Image::BitmapData in (from, part.getX(), part.getY(), part.getWidth(), part.getHeight()), out (to, Image::BitmapData::writeOnly);
    const int each = in.pixelStride;
    std::vector<float> row ((size_t) (part.getWidth() * each));
    for (int y = 0; y < h; ++y)
    {
        std::fill (row.begin(), row.end(), 0.f);
        const auto& d = down[(size_t) y];
        for (size_t k = 0; k < d.share.size(); ++k)
        {
            const auto* line = in.getLinePointer (d.first + (int) k);
            for (size_t x = 0; x < row.size(); ++x) row[x] += d.share[k] * line[x];
        }
        auto* o = out.getLinePointer (y);
        for (int x = 0; x < w; ++x, o += out.pixelStride)
            for (int c = 0; c < each; ++c)
            {
                float sum = .5f;
                const auto& a = across[(size_t) x];
                for (size_t k = 0; k < a.share.size(); ++k) sum += a.share[k] * row[(size_t) ((a.first + (int) k) * each + c)];
                o[c] = (juce::uint8) sum;
            }
    }
    return to;
}
}

// ---- the lists

void Editor::Look::drawComboBox (juce::Graphics& g, int w, int h, bool, int, int, int, int, juce::ComboBox& box)
{
    const auto r = Rectangle<int> (w, h).toFloat().reduced (.5f);
    g.setColour (well);
    g.fillRoundedRectangle (r, (float) h * .16f);
    g.setColour (box.hasKeyboardFocus (true) ? amber : rim);
    g.drawRoundedRectangle (r, (float) h * .16f, 1);
    juce::Path p;
    const float s = (float) h * .13f, x = (float) w - (float) h * .55f, y = (float) h * .46f;
    p.addTriangle (x - s, y, x + s, y, x, y + s * 1.2f);
    g.setColour (amber);
    g.fillPath (p);
}
juce::Font Editor::Look::getComboBoxFont (juce::ComboBox& box) { return juce::Font (juce::FontOptions (face).withHeight ((float) box.getHeight() * .56f)); }
juce::Font Editor::Look::getPopupMenuFont() { return juce::Font (juce::FontOptions (face).withHeight (18)); }
void Editor::Look::positionComboBoxText (juce::ComboBox& box, juce::Label& label)
{
    label.setBounds (4, 0, box.getWidth() - box.getHeight(), box.getHeight());
    label.setFont (getComboBoxFont (box));
}

// ---- the window

Editor::Editor (Processor& p) : AudioProcessorEditor (p), processor (p)
{
    look.face = juce::Typeface::createSystemTypefaceFor (art::BarlowSemiCondensedMedium_ttf, art::BarlowSemiCondensedMedium_ttfSize);
    look.setColour (juce::ComboBox::textColourId, white);
    look.setColour (juce::PopupMenu::backgroundColourId, Colour (0xff1b1e23));
    look.setColour (juce::PopupMenu::textColourId, white);
    look.setColour (juce::PopupMenu::highlightedBackgroundColourId, amber);
    look.setColour (juce::PopupMenu::highlightedTextColourId, juce::Colours::black);
    front = load (art::front_jpg, art::front_jpgSize); // as every other picture
    parts[0] = { load (art::module_knob_strip_png, art::module_knob_strip_pngSize), 12, {} };
    parts[1] = { load (art::module_light_strip_png, art::module_light_strip_pngSize), 2, {} };
    parts[2] = { load (art::module_pot_strip_png, art::module_pot_strip_pngSize), 60, {} };
    parts[3] = { load (art::module_push_red_strip_png, art::module_push_red_strip_pngSize), 3, {} };
    parts[4] = { load (art::module_push_white_strip_png, art::module_push_white_strip_pngSize), 3, {} };
    parts[5] = { load (art::module_jack_strip_png, art::module_jack_strip_pngSize), 2, {} };

    // What is where comes from the same file the panel was rendered from
    const auto plan = juce::JSON::parse (juce::String::fromUTF8 (art::front_json, art::front_jsonSize));
    const auto number = [] (const juce::var& v, int i) { return (float) (double) v[i]; };
    static const char* const names[] = { "module_knob", "module_light", "module_pot", "module_push_red", "module_push_white", "module_jack" };
    static constexpr Kind kinds[] = { knob, light, pot, record, clear, jack };
    int seen[6] = {};
    for (const auto& c : *plan["controls"].getArray())
        for (int k = 0; k < 6; ++k)
            if (c["part"] == names[k])
            {
                const int i = seen[k]++;
                controls.push_back ({ k == 4 && i ? setup : kinds[k], i, { number (c["at"], 0), number (c["at"], 1) }, (float) (double) c["size"], k, -1 });
            }
    for (int i = 0; i < 2; ++i)
    {
        const auto& b = plan["screens"][i]["box"];
        glass[i].box = { number (b, 0), number (b, 1), number (b, 2), number (b, 3) };
    }

    for (int i = 0; i < 5; ++i)
    {
        const juce::String id = i < 4 ? "jack" + juce::String (i + 1) : "channel";
        addAndMakeVisible (boxes[i]);
        boxes[i].setLookAndFeel (&look);
        boxes[i].addItemList (p.parameters.getParameter (id)->getAllValueStrings(), 1);
        boxes[i].setTitle (i < 4 ? "Test signal for jack " + juce::String (i + 1) : "MIDI channel");
        links[i] = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment> (p.parameters, id, boxes[i]);
    }
    dots = processor.screen;
    for (auto& c : controls) c.frame = frameOf (c);
    name = processor.firmwareName();
    sounding = processor.hasSound();
    setOpaque (true);
    setResizable (true, true);
    setResizeLimits (width / 2, height / 2, width * 2, height * 2);
    getConstrainer()->setFixedAspectRatio ((double) width / height);
    setSize (width, height);
    startTimerHz (30);
}

Editor::~Editor()
{
    for (auto& b : boxes) b.setLookAndFeel (nullptr);
}

juce::Font Editor::font (float size, float spacing) const { return juce::Font (juce::FontOptions (look.face).withHeight (size)).withExtraKerningFactor (spacing); }

Rectangle<int> Editor::area (Rectangle<float> r) const { return (r * ((float) getWidth() / (float) width)).getSmallestIntegerContainer(); }

void Editor::resized()
{
    for (int i = 0; i < 4; ++i) boxes[i].setBounds (area ({ (i % 2 ? middle : left) + 26, 442.f + (float) (i / 2) * 54, 270, 38 }));
    boxes[4].setBounds (area ({ 976, 589, 172, 28 }));
}

void Editor::prepare (float wanted)
{
    if (juce::approximatelyEqual (wanted, sharp)) return;
    sharp = wanted;
    shownFront = fitted (front, front.getBounds(), juce::roundToInt ((float) width * sharp), juce::roundToInt ((float) height * sharp));
    {
        juce::Graphics g (shownFront);
        g.addTransform (juce::AffineTransform::scale (sharp));
        words (g);
    }
    for (auto& p : parts)
        for (auto& i : p.small) i = {};
    const float r = 17 * 1.7f;
    halo = Image (Image::ARGB, juce::roundToInt (r * 2 * sharp), juce::roundToInt (r * 2 * sharp), true);
    {
        juce::Graphics g (halo);
        const auto b = halo.getBounds().toFloat();
        g.setGradientFill (juce::ColourGradient (amber.withAlpha (.4f), b.getCentre(), amber.withAlpha (0.f), { b.getRight(), b.getCentreY() }, true));
        g.fillEllipse (b);
    }
    for (int i = 0; i < 2; ++i)
    {
        glass[i].image = Image (Image::ARGB, juce::roundToInt (glass[i].box.getWidth() * sharp), juce::roundToInt (glass[i].box.getHeight() * sharp), true);
        drawScreen (i, 0, runr::kDown);
    }
}

const Image& Editor::picture (const Control& c)
{
    auto& p = parts[c.part];
    // the two white buttons are different sizes, so the small one has frames of its own further along
    auto& small = p.small[c.frame + (c.kind == setup ? p.frames : 0)];
    if (small.isNull())
    {
        const int tile = p.whole.getWidth(), to = juce::roundToInt (c.size * 1.1f * sharp);
        small = fitted (p.whole, { 0, c.frame * tile, tile, tile }, to, to);
    }
    return small;
}

// ARGB, because a Mac makes every image that way, whatever it is asked for.
// The firmware's dots, as squares with true edges at any size. Only the rows asked for.
void Editor::drawScreen (int which, int from, int to)
{
    auto& image = glass[which].image;
    const int w = image.getWidth(), h = image.getHeight();
    const float ex = (float) runr::kAcross / (float) w, ey = (float) runr::kDown / (float) h;
    const int y0 = juce::jmax (0, (int) std::floor ((float) from / ey)), y1 = juce::jmin (h, (int) std::ceil ((float) to / ey));
    if (y1 <= y0) return;
    Image::BitmapData out (image, 0, y0, w, y1 - y0, Image::BitmapData::writeOnly);
    std::vector<float> line ((size_t) w), other ((size_t) w);
    const auto across = [&] (int row, std::vector<float>& l) {
        const auto* d = dots.data() + juce::jlimit (0, runr::kDown - 1, row) * runr::kAcross;
        for (int x = 0; x < w; ++x)
        {
            const float a = (float) x * ex, b = a + ex;
            const int k = (int) a, n = juce::jmin (runr::kAcross - 1, (int) (b - 1e-4f));
            const float second = n > k ? (b - (float) n) / ex : 0;
            l[(size_t) x] = (1 - second) * d[k] + second * d[n];
        }
    };
    int have = -1, haveNext = -1;
    for (int y = y0; y < y1; ++y)
    {
        const float a = (float) y * ey, b = a + ey;
        const int k = (int) a, n = juce::jmin (runr::kDown - 1, (int) (b - 1e-4f));
        const float second = n > k ? (b - (float) n) / ey : 0;
        if (k != have) across (have = k, line);
        if (second > 0 && n != haveNext) across (haveNext = n, other);
        auto* o = out.getLinePointer (y - y0);
        for (int x = 0; x < w; ++x, o += out.pixelStride)
        {
            const float v = (1 - second) * line[(size_t) x] + (second > 0 ? second * other[(size_t) x] : 0.f);
            reinterpret_cast<juce::PixelARGB*> (o)->setARGB (255, (juce::uint8) (244 * v), (juce::uint8) (250 * v), (juce::uint8) (255 * v));
        }
    }
}

void Editor::words (juce::Graphics& g) const // everything in the trays that never changes
{
    const auto put = [&] (const juce::String& s, float x, float y, float w, float size, Colour c, float spacing = 0) {
        g.setColour (c);
        g.setFont (font (size, spacing));
        g.drawText (s, Rectangle<float> (x, y, w, size * 1.2f), juce::Justification::centredLeft, false);
    };
    put ("TEST SIGNALS", left, 399, 200, 19, white, .1f);
    put ("A DAW has no cables, so these stand in for them", left + 146, 400, 420, 17, soft);
    for (int i = 0; i < 4; ++i) put (juce::String (i + 1), i % 2 ? middle : left, 447.f + (float) (i / 2) * 54, 20, 24, white);
    put ("FIRMWARE", left, 591, 200, 19, white, .1f);
    put ("CONTROLLER", middle, 591, 200, 19, white, .1f);
    static const char* const rows[][2] = { { "Encoders", "21 to 24" }, { "Record", "81" }, { "Pressing them", "111 to 114" }, { "Clear, held", "82" }, { "Pots", "51 to 54" }, { "Setup", "83" } };
    for (int i = 0; i < 6; ++i)
    {
        const float x = i % 2 ? middle + 196 : middle, y = 630.f + (float) (i / 2) * 26;
        put (rows[i][0], x, y, 120, 18, soft);
        put (rows[i][1], x + (i % 2 ? 84.f : 104.f), y, 90, 18, white);
    }
    put ("Unofficial. Not made or supported by Cutlasses.", left, 713, 290, 15, soft);
    put ("CC numbers. The encoders send how far they turned", middle, 713, 330, 15, faint);
}

void Editor::paint (juce::Graphics& g)
{
    ++paints;
    const float scale = (float) getWidth() / (float) width;
    prepare (juce::jmin (3.f, scale * juce::jmax (1.f, g.getInternalContext().getPhysicalPixelScaleFactor())));
    const float per = scale / sharp; // from the pictures' dots to the window's points
    const auto clip = g.getClipBounds();
    const auto draw = [&] (const Image& image, Point<float> corner) { // on a whole dot, so nothing is blurred
        const Point<float> d { std::round (corner.x * sharp), std::round (corner.y * sharp) };
        const auto r = Rectangle<float> (d.x, d.y, (float) image.getWidth(), (float) image.getHeight()) * per;
        if (clip.toFloat().intersects (r)) g.drawImageTransformed (image, juce::AffineTransform::translation (d).scaled (per));
    };
    draw (shownFront, {});
    for (const auto& s : glass) draw (s.image, s.box.getPosition());
    for (const auto& c : controls)
        if (c.kind == light && c.frame) draw (halo, c.at - Point<float> (17, 17) * 1.7f);
    for (const auto& c : controls) draw (picture (c), c.at - Point<float> (c.size, c.size) * .55f);

    if (! clip.intersects (area (nameplate))) return;
    g.addTransform (juce::AffineTransform::scale (scale));
    g.setColour (white);
    g.setFont (font (40, .02f));
    g.drawText (name, nameplate.withTrimmedLeft (6).withHeight (46), juce::Justification::centredLeft, true);
    g.setColour (said.isEmpty() && sounding ? soft : amber);
    g.setFont (font (17));
    const juce::String usual = ! sounding ? "It isn't running: nothing is asking it for sound. In the app, look in Options, Audio/MIDI Settings" : "Drop a .runr or a Gloop .bin on this window, or click here, to put another in";
    g.drawFittedText (said.isEmpty() ? usual : said, nameplate.withTrimmedLeft (6).withTrimmedTop (50).withHeight (44).toNearestInt(), juce::Justification::topLeft, 2, 1);
}

void Editor::paintOverChildren (juce::Graphics& g)
{
    if (! hovering) return;
    g.fillAll (juce::Colours::black.withAlpha (.7f));
    const auto r = getLocalBounds().toFloat().reduced ((float) getWidth() * .02f);
    g.setColour (amber);
    g.drawRoundedRectangle (r, 10, 3);
    g.setFont (font ((float) getWidth() * .05f, .04f));
    g.setColour (white);
    g.drawText ("DROP IT IN", r, juce::Justification::centred, false);
}

// ---- what changed

int Editor::frameOf (const Control& c) const
{
    const auto& l = processor.lights;
    const auto button = [&] (bool lit) { return held && held->kind == c.kind ? 1 : lit ? 2 : 0; };
    switch (c.kind)
    {
        case knob: return (int) std::floor ((processor.angles[c.i] - 6 * std::floor (processor.angles[c.i] / 6)) * 2) % 12; // the 12 are one ridge's worth of turn
        case pot: return juce::jlimit (0, 59, juce::roundToInt (processor.pots[c.i]->getValue() * 59));
        case light: return l.column[c.i];
        case record: return button (l.record);
        case clear: return button (false);
        case setup: return button (l.setup);
        case jack: return c.i > 1 && c.i < 6 && processor.jacks[c.i - 2]->getValue() > 0;
        case nothing: break;
    }
    return 0;
}

void Editor::timerCallback()
{
    for (auto& c : controls)
        if (const int f = frameOf (c); f != c.frame)
        {
            c.frame = f;
            repaint (area (Rectangle<float> (c.size, c.size).withCentre (c.at).expanded (c.kind == light ? c.size * 1.3f : c.size * .08f)));
        }

    int top = runr::kDown, bottom = 0;
    for (int y = 0; y < runr::kDown; ++y)
        if (std::memcmp (dots.data() + y * runr::kAcross, processor.screen.data() + y * runr::kAcross, runr::kAcross) != 0)
        {
            top = juce::jmin (top, y);
            bottom = y + 1;
        }
    if (bottom)
    {
        dots = processor.screen;
        for (int i = 0; i < 2; ++i)
        {
            if (sharp > 0) drawScreen (i, top, bottom);
            const auto& b = glass[i].box;
            const float each = b.getHeight() / runr::kDown;
            repaint (area ({ b.getX(), b.getY() + (float) top * each, b.getWidth(), (float) (bottom - top) * each }).expanded (1));
        }
    }

    if (processor.trouble.isNotEmpty()) say (std::exchange (processor.trouble, {}));
    if (said.isNotEmpty() && Processor::clock() - saidAt > 8000) say ({});
    if (const auto now = processor.hasSound(); now != sounding)
    {
        sounding = now;
        repaint (area (nameplate));
    }
    if (const auto now = processor.firmwareName(); now != name)
    {
        name = now;
        repaint (area (nameplate));
    }
}

void Editor::say (const juce::String& s)
{
    said = s;
    saidAt = Processor::clock();
    repaint (area (nameplate));
}

// ---- another firmware

void Editor::hover (bool on)
{
    hovering = on;
    repaint();
}

void Editor::filesDropped (const juce::StringArray& files, int, int)
{
    hover (false);
    putIn (juce::File (files[0]));
}

void Editor::putIn (const juce::File& f)
{
    const auto wrong = processor.drop (f);
    processor.log ("dropped " + f.getFileName() + (wrong.isEmpty() ? "" : ": " + wrong));
    say (wrong.isEmpty() ? f.getFileName() + " is in" : wrong);
}

void Editor::choose()
{
    juce::PopupMenu menu;
    menu.setLookAndFeel (&look);
    const juce::Component::SafePointer<Editor> safe (this);
    menu.addItem ("Open a firmware file...", [safe] {
        if (! safe) return;
        safe->chooser = std::make_unique<juce::FileChooser> ("Open a firmware", juce::File(), "*.runr;*.bin");
        safe->chooser->launchAsync (juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles, [safe] (const juce::FileChooser& c) {
            if (safe && c.getResult().existsAsFile()) safe->putIn (c.getResult());
        });
    });
    menu.addItem ("The original, from Cutlasses' GitHub...", [safe] { if (safe) safe->askCutlasses(); });
    menu.addItem ("ForeHead, which comes with Runr", ! processor.isBuiltIn(), false, [safe] { if (safe) safe->processor.takeOut(); });
    menu.showMenuAsync (juce::PopupMenu::Options().withTargetScreenArea (localAreaToGlobal (area (nameplate.withHeight (46)))));
}

// Off the message thread, so nothing waits for the internet
void Editor::askCutlasses()
{
    say ("Looking at Cutlasses' GitHub...");
    juce::Thread::launch ([safe = juce::Component::SafePointer<Editor> (this)] {
        juce::MessageManager::callAsync ([safe, all = cutlasses::list()] { if (safe) safe->offer (all); });
    });
}

void Editor::offer (const std::vector<cutlasses::Version>& all)
{
    say (all.empty() ? "Couldn't reach Cutlasses' GitHub" : "");
    if (all.empty()) return;
    juce::PopupMenu menu;
    menu.setLookAndFeel (&look);
    const juce::Component::SafePointer<Editor> safe (this);
    for (const auto& v : all)
        menu.addItem (shelf::nameOf (v.name.upToLastOccurrenceOf (".", false, false) + "-"), [safe, v] {
            if (! safe) return;
            safe->say ("Fetching " + v.name + "...");
            juce::Thread::launch ([safe, v] {
                juce::MessageManager::callAsync ([safe, file = cutlasses::get (v)] {
                    if (! safe) return;
                    if (file == juce::File()) safe->say ("Couldn't fetch it from Cutlasses' GitHub");
                    else safe->putIn (file);
                    file.deleteFile();
                });
            });
        });
    menu.showMenuAsync (juce::PopupMenu::Options().withTargetScreenArea (localAreaToGlobal (area (nameplate.withHeight (46)))));
}

// ---- the mouse

const Editor::Control* Editor::find (Point<float> p) const
{
    for (const auto& c : controls)
        if (c.kind != light && c.kind != jack && p.getDistanceFrom (c.at) <= c.size / 2 + 4) return &c;
    return nullptr;
}

void Editor::mouseMove (const juce::MouseEvent& e)
{
    const auto p = e.position * ((float) width / (float) getWidth());
    setMouseCursor (find (p) || nameplate.contains (p) ? juce::MouseCursor::PointingHandCursor : juce::MouseCursor::NormalCursor);
}

void Editor::mouseDown (const juce::MouseEvent& e)
{
    last = e.position * ((float) width / (float) getWidth());
    held = find (last);
    far = 0;
    pressedAt = Processor::clock();
    if (! held)
    {
        if (nameplate.contains (last)) choose();
        return;
    }
    switch (held->kind)
    {
        case knob: processor.with ([&] (auto& f) { f.remember (held->i); }); break;
        case pot: processor.pots[held->i]->beginChangeGesture(); break;
        case record: processor.with ([&] (auto& f) { f.record (true, pressedAt); }); processor.log ("mouse: Record"); break;
        case clear: processor.with ([&] (auto& f) { f.clear (true, pressedAt); }); processor.log ("mouse: Clear down"); break;
        case setup: processor.with ([&] (auto& f) { f.setup (true, pressedAt); }); processor.log ("mouse: Setup"); break;
        case nothing: case light: case jack: break;
    }
    timerCallback();
}

void Editor::mouseDrag (const juce::MouseEvent& e)
{
    if (! held) return;
    const auto p = e.position * ((float) width / (float) getWidth());
    const double by = (double) (last.y - p.y) + (double) (p.x - last.x), now = Processor::clock();
    last = p;
    far += std::abs (by);
    if (juce::approximatelyEqual (by, 0.)) return;
    if (held->kind == knob && far > 4 && now > quietUntil[held->i])
    {
        processor.with ([&] (auto& f) { f.turn (held->i, by, now); });
        processor.angles[held->i] += by * 3;
    }
    else if (held->kind == pot)
    {
        auto* v = processor.pots[held->i];
        const float was = v->getValue();
        float n = was + (float) by * .007f;
        if ((was - .5f) * (n - .5f) < 0) n = .5f; // stops at straight up
        v->setValueNotifyingHost (juce::jlimit (0.f, 1.f, n));
    }
}

void Editor::mouseUp (const juce::MouseEvent&)
{
    if (! held) return;
    const double now = Processor::clock();
    const int i = held->i;
    switch (held->kind)
    {
        case knob:
            if (far > 4 && ! (far < 16 && now - pressedAt < 250))
            {
                processor.log ("mouse: turned " + juce::String (i + 1));
                break;
            }
            processor.with ([&] (auto& f) {
                if (far > 4) f.putBack (i);
                f.click (i, now);
            });
            quietUntil[i] = now + 250;
            processor.log ("mouse: click " + juce::String (i + 1));
            break;
        case pot: processor.pots[i]->endChangeGesture(); break;
        case record: processor.with ([&] (auto& f) { f.record (false, now); }); break;
        case clear: processor.with ([&] (auto& f) { f.clear (false, now); }); break;
        case setup: processor.with ([&] (auto& f) { f.setup (false, now); }); break;
        case nothing: case light: case jack: break;
    }
    held = nullptr;
    timerCallback();
}
