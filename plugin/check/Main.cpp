// Plays the whole plugin as a DAW and a controller would, faster than real time, and says what is wrong.
#include "../Editor.h"
#include "TheFirmware.h"
#include <iostream>

int main (int argc, char** argv)
{
    const juce::ScopedJuceInitialiser_GUI gui;
    const juce::TemporaryFile shelfFolder;
    shelf::elsewhere = shelfFolder.getFile();
    auto plugin = std::make_unique<Processor>();
    constexpr int block = 480;
    double ms = 1e9; // a clock of its own
    constexpr float silent = 1e-9f; // the reverbs hold a speck far below this, to stay quick
    int wrong = 0, sample = 0;
    juce::AudioBuffer<float> sound (2, block);
    juce::MidiBuffer midi;
    const auto say = [&] (bool ok, const char* what) { std::cout << (ok ? "PASS  " : "FAIL  ") << what << std::endl; wrong += ! ok; };
    const auto send = [&] (int number, int value) { midi.addEvent (juce::MidiMessage::controllerEvent (10, number, value), 0); };
    struct Heard { float a = 0, b = 0; };
    const auto play = [&] (double seconds, bool tone) {
        Heard h;
        for (int k = 0; k < juce::roundToInt (seconds * 100); ++k)
        {
            for (int i = 0; i < block; ++i, ++sample)
            {
                const double t = sample / 48000., word = std::pow (std::max (0., std::sin (t * 9)), 2);
                const float v = tone ? (float) (.2 * word * std::sin (t * 2 * M_PI * 150)) : 0.f;
                sound.setSample (0, i, v);
                sound.setSample (1, i, v);
            }
            plugin->processBlock (sound, midi);
            midi.clear();
            plugin->tick (ms += 10);
            h.a = std::max (h.a, sound.getMagnitude (0, 0, block));
            h.b = std::max (h.b, sound.getMagnitude (1, 0, block));
        }
        return h;
    };
    const auto press = [&] (int number) { send (number, 127); play (.05, false); send (number, 0); play (.3, false); };
    const auto inside = [&] (auto&& f) { plugin->with ([&] (auto& firmware) { f (static_cast<TheFirmware&> (firmware).inside()); }); };
    forehead::HeadSet two;
    int step = 0;
    const auto look = [&] { inside ([&] (auto& p) { two = p.headSet (1); step = p.stepNow(); }); };

    plugin->setPlayConfigDetails (2, 2, 48000, block);
    plugin->prepareToPlay (48000, block);
    auto h = play (1, true);
    say (h.a < silent && h.b < silent, "empty: nothing passes through");
    send (cc::record, 127);
    h = play (6, true);
    say (h.a < silent, "recording: nothing passes through");
    send (cc::record, 0);
    press (cc::record);
    h = play (2, false);
    say (h.a > .05f && h.b > .05f, "the loop plays");
    for (int i = 0; i < 4; ++i) send (cc::pot + i, i == 1 ? 64 : 0);
    play (.3, false);
    h = play (3, false);
    say (h.a > .05f && h.b < 1e-4f, "head 2 alone comes out of A only");
    for (int i = 0; i < 4; ++i) send (cc::pot + i, i < 3 ? 64 : 0);
    play (.1, false);

    const auto channel = [&] (int n) { plugin->parameters.getParameter ("channel")->setValueNotifyingHost ((float) n / 16.f); };
    channel (3); // the controller is on 10
    look();
    const auto deaf = two;
    for (int k = 0; k < 20; ++k) { send (cc::knob + 1, 9); play (.02, false); }
    look();
    say (juce::exactlyEqual (two.pos, deaf.pos), "it takes no notice of another MIDI channel");
    channel (10);

    // A hand on a real knob lets go and takes hold again, so there is a rest between twists
    const auto four = [&] { forehead::HeadSet f; inside ([&] (auto& p) { f = p.headSet (3); }); return f; };
    const auto twist = [&] (int by) { for (int k = 0; k < 10; ++k) { send (cc::knob + 3, by); play (.03, false); } play (.4, false); };
    bool longer = true;
    for (int k = 0; k < 10; ++k)
    {
        const double was = four().z;
        twist (9);
        longer = longer && four().z >= was;
    }
    say (longer && four().z > .9999 && four().pos < .0001, "Size to the right only ever gets longer, up to the whole loop");
    bool shorter = true;
    for (int k = 0; k < 10; ++k)
    {
        const double was = four().z;
        twist (119);
        shorter = shorter && four().z <= was;
    }
    say (shorter && four().z < .01, "and to the left only shorter");

    press (cc::press + 1); // Size to Position
    look();
    const auto before = two;
    for (int k = 0; k < 40; ++k) { send (cc::knob + 1, 1); play (.02, false); }
    look();
    say (two.pos > before.pos && two.pos - before.pos < .02, "a slow turn moves Position a little");
    const double slow = two.pos - before.pos;
    for (int k = 0; k < 10; ++k) { send (cc::knob + 1, 122); play (.02, false); }
    look();
    say (two.pos < before.pos + slow - .01, "a fast turn back moves it a lot");
    const auto still = two;
    play (1, false);
    send (cc::knob + 1, 2);
    play (.03, false);
    press (cc::press + 1);
    look();
    say (step == 2 && juce::exactlyEqual (two.pos, still.pos) && juce::exactlyEqual (two.z, still.z), "a press that nudges the knob changes nothing but the step");

    const auto clicks = [&] (int number, int times) { for (int k = 0; k < times; ++k) press (number); };
    const auto spin = [&] (int number, int by, int times) { for (int k = 0; k < times; ++k) { send (number, by & 127); play (.03, false); } play (.3, false); };
    forehead::State now;
    const auto see = [&] { play (.05, false); inside ([&] (auto& p) { now = p.state(); }); return now.heads[1]; };
    press (cc::press + 1); // Pitch to Direction
    spin (cc::knob + 1, -6, 4);
    look();
    int down = 0;
    for (int k = 0; k < 6; ++k) { const double was = see().at; down += see().at < was; } // but for one trip round the loop
    say (step == 3 && two.back && down >= 5, "Direction to the left plays it backwards");
    spin (cc::knob + 1, 6, 4);
    press (cc::press + 1);

    const auto jack = [&] (int n, int kind) { plugin->jacks[n]->setValueNotifyingHost ((float) kind / (float) (runr::Signals::count - 1)); };
    press (cc::setup);
    spin (cc::knob, 14, 1); // jack 1 to jack 2, which works head 2
    spin (cc::knob + 1, 14, 7); // POS to TRIG
    play (2, false);
    say (see().playing, "with looping on, a head on TRIG loops");
    press (cc::record);
    play (.5, false);
    say (! see().playing, "Record turns looping off, and it waits");
    jack (1, 7);
    play (1.1, false);
    say (see().playing, "a trigger plays it");
    jack (1, 0);
    play (4, false);
    say (! see().playing, "once, and then it waits again");
    press (cc::record);
    spin (cc::knob + 1, -14, 7); // back to POS
    play (.6, false);
    say (see().playing, "Record turns looping on again");

    clicks (cc::setup, 2); // Colour
    for (int k = 0; k < 4; ++k) send (cc::pot + k, k == 1 ? 64 : 0);
    play (.5, false);
    const float dry = play (3, false).a;
    press (cc::press + 1);
    spin (cc::knob + 1, 14, 2); // Heat to Low Pass
    clicks (cc::press + 1, 2);
    spin (cc::knob + 1, 40, 5);
    int kind = -1;
    inside ([&] (auto& p) { kind = p.effectNow (0); });
    const float wet = play (3, false).a;
    say (kind == forehead::Colour::lowPass && wet < dry * .9f && wet > 0, "Low Pass takes the top off");
    send (cc::clear, 127);
    play (1.2, false);
    send (cc::clear, 0);
    play (.3, false);
    h = play (3, false);
    say (std::abs (h.a - dry) < .15f * dry, "Clear on the Colour page takes the effect off and keeps the loop");
    clicks (cc::setup, 2);
    for (int i = 0; i < 4; ++i) send (cc::pot + i, i < 3 ? 64 : 0);
    play (.3, false);

    const auto picture = [] (juce::Component& shown, const juce::String& name) {
        const auto file = juce::File::getCurrentWorkingDirectory().getChildFile (name);
        file.deleteFile();
        juce::FileOutputStream out (file);
        juce::PNGImageFormat().writeImageToStream (shown.createComponentSnapshot (shown.getLocalBounds(), true, 2), out);
    };
    channel (0);
    std::unique_ptr<juce::AudioProcessorEditor> window (plugin->createEditor());
    for (int k = 0; k < 10; ++k) { send (cc::knob + 1, 127); play (.03, false); }
    if (argc > 1)
    {
        picture (*window, argv[1]);
    }
    {
        // The big screen, as the window shows it, against what the firmware drew
        static_cast<Editor&> (*window).timerCallback();
        const auto seen = window->createComponentSnapshot (window->getLocalBounds(), true, 1);
        int off = 0;
        for (int y = 0; y < 64; ++y)
            for (int x = 0; x < 128; ++x)
                off += (seen.getPixelAt (512 + x * 5 + 2, 36 + y * 5 + 2).getBrightness() > .5f) != (plugin->screen[(size_t) (y * 128 + x)] != 0);
        say (off == 0, "the window shows the firmware's screen, dot for dot");
    }
    window.reset();
    say (true, "the window opens and closes");

    press (cc::setup);
    press (cc::setup);
    press (cc::press); // head 1: both, then A only
    juce::MemoryBlock saved;
    plugin->getStateInformation (saved);
    clicks (cc::setup, 3);
    auto again = std::make_unique<Processor>();
    again->setPlayConfigDetails (2, 2, 48000, block);
    again->setStateInformation (saved.getData(), (int) saved.getSize());
    again->prepareToPlay (48000, block);
    double pan = 9;
    again->with ([&] (auto& f) { pan = static_cast<TheFirmware&> (f).inside().settings().pan[0]; });
    say (pan < -.99 && std::abs (again->pots[3]->getValue()) < .01f && std::abs (again->pots[0]->getValue() - .504f) < .01f, "a project keeps the outputs and the volumes");
    again.reset();

    send (cc::clear, 127);
    play (.5, false);
    send (cc::clear, 0);
    h = play (1, false);
    say (h.a > .05f, "half a second of Clear does nothing");
    send (cc::clear, 127);
    play (1.2, false);
    send (cc::clear, 0);
    h = play (1, true);
    say (h.a < silent && h.b < silent, "a second of Clear empties it");
    for (double rate : { 44100., 96000., 192000. })
    {
        plugin->setPlayConfigDetails (2, 2, rate, block);
        plugin->prepareToPlay (rate, block);
        press (cc::record);
        play (2, true);
        press (cc::record);
        h = play (1, false);
        say (h.a > .02f && h.a < 1.f, ("records and plays at " + juce::String (rate)).toRawUTF8());
    }

    {
        const auto versions = cutlasses::list (R"({"tree":[{"path":"firmware/Gloop_1_4_0.bin"},{"path":"firmware/Other/Gloop_1_4_1_beta.bin"},{"path":"firmware/Other/Gloop_seed_prototype_1_3_0.bin"},{"path":"README.md"}]})");
        say (versions.size() == 2 && versions[0].path == "firmware/Other/Gloop_1_4_1_beta.bin" && shelf::nameOf ("Gloop_1_4_0-") == "GLOOP 1.4.0", "it can read Cutlasses' list of versions");
        if (juce::SystemStats::getEnvironmentVariable ("RUNR_ONLINE", {}).isNotEmpty())
        {
            const auto fetched = cutlasses::get ({ "Gloop_1_4_0.bin", "firmware/Gloop_1_4_0.bin" });
            say (fetched.getSize() == 117644, "online: 1.4.0 comes from Cutlasses' GitHub");
            fetched.deleteFile();
        }
    }

    // the same firmware from a file, and another one
    plugin->setPlayConfigDetails (2, 2, 48000, block);
    plugin->prepareToPlay (48000, block);
    for (int i = 2; i < argc; ++i)
    {
        const auto dropped = juce::File::getCurrentWorkingDirectory().getChildFile (argv[i]);
        const auto why = plugin->drop (dropped);
        say (why.isEmpty() && ! plugin->isBuiltIn(), ("opens " + dropped.getFileName() + " " + why).toRawUTF8());
        for (int k = 0; k < 4; ++k) send (cc::pot + k, 64);
        if (dropped.hasFileExtension ("bin")) play (8, false); // an original starts slowly, with its name on the screen
        press (cc::record);
        play (2, true);
        press (cc::record);
        h = play (2, false);
        say (h.a > .02f && h.a < 1.5f, ("plays " + plugin->firmwareName()).toRawUTF8());
        if (dropped.getFileName().startsWith ("Gloop_")) // where the original writes what a knob does
        {
            const auto top = [&] { return std::vector<uint8_t> (plugin->screen.begin() + 128 * 3 + 88, plugin->screen.begin() + 128 * 3 + 126); };
            const auto was = top();
            send (cc::knob + 3, 3);
            play (.6, false);
            say (top() != was, "a controller's knob turns its knob");
            send (cc::knob + 3, 125);
            play (.6, false);
        }
        window.reset (plugin->createEditor());
        picture (*window, juce::String (argv[1]) + "-" + plugin->firmwareName().replaceCharacter (' ', '-') + ".png");
        window.reset();
        plugin->getStateInformation (saved);
        auto other = std::make_unique<Processor>();
        other->setStateInformation (saved.getData(), (int) saved.getSize());
        say (other->firmwareName() == plugin->firmwareName() && ! other->isBuiltIn(), "a project opens with that firmware in it");
    }
    if (argc > 2)
    {
        const auto junk = juce::File::createTempFile (".runr");
        junk.replaceWithText ("not a firmware");
        const auto was = plugin->firmwareName();
        say (plugin->drop (junk).isNotEmpty() && plugin->firmwareName() == was, "a file that isn't a firmware changes nothing");
        junk.deleteFile();
        plugin->takeOut();
        say (plugin->isBuiltIn() && plugin->firmwareName() == "FOREHEAD", "and back to the one it came with");
    }
    shelf::folder().deleteRecursively();
    std::cout << (wrong ? "NOT RIGHT" : "ALL PASSED") << std::endl;
    return wrong != 0;
}
