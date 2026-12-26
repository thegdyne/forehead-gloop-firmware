// One firmware, running: its file, its memory, and a hand on each knob.
#pragma once
#include "../runr/File.h"
#include "../runr/Knob.h"
#include <juce_core/juce_core.h>
#include <vector>

const runr::File* builtInFirmware();

struct Unit
{
    Unit (const runr::File& f, int newRate, const juce::String& kept) : file (f), firmware (f.make()), rate (newRate)
    {
        firmware->load (kept.toRawUTF8());
        memory.resize (firmware->floatsNeeded (rate));
        firmware->begin (rate, memory.data(), (uint32_t) juce::Random::getSystemRandom().nextInt (0x7fffffff) + 1);
    }
    ~Unit() { file.end (firmware); }

    juce::String saved() const
    {
        char text[2048] = {};
        firmware->save (text, sizeof (text));
        return juce::String::fromUTF8 (text);
    }

    const runr::File& file;
    runr::Firmware* const firmware;
    const int rate;
    std::vector<float> memory;
    runr::Knob knobs[runr::kColumns];

    JUCE_DECLARE_NON_COPYABLE (Unit)
};

// Runr keeps a copy of each file dropped on it, named after what is in it. So a project finds its firmware again, and making the
// file again while it is open does no harm. A file is never let go of once it is open: something may still be using it.
namespace shelf
{
inline juce::File elsewhere; // for the check
inline juce::File folder()
{
    if (elsewhere != juce::File()) return elsewhere;
    auto base = juce::File::getSpecialLocation (juce::File::userApplicationDataDirectory);
   #if JUCE_MAC
    base = base.getChildFile ("Application Support");
   #endif
    return base.getChildFile ("Rumination Lab/Gloop Firmware Runr/Firmware");
}
inline juce::File at (const juce::String& id) { return folder().getChildFile (juce::File::createLegalFileName (id) + ".runr"); }

inline juce::String keep (const juce::File& dropped) // its id, or nothing
{
    juce::MemoryBlock data;
    if (! dropped.loadFileAsData (data) || data.isEmpty()) return {};
    juce::uint64 mark = 14695981039346656037ull;
    for (const auto byte : data) mark = (mark ^ (juce::uint8) byte) * 1099511628211ull;
    const auto id = dropped.getFileNameWithoutExtension() + "-" + juce::String::toHexString ((juce::int64) mark);
    const auto to = at (id);
    if (to.existsAsFile() || (folder().createDirectory().wasOk() && to.replaceWithData (data.getData(), data.getSize()))) return id;
    return {};
}

inline const runr::File* open (const juce::String& id, juce::String& why)
{
    if (id.isEmpty()) return builtInFirmware();
    if (! at (id).existsAsFile())
    {
        why = "This project's firmware isn't on this computer: " + id;
        return nullptr;
    }
    auto library = std::make_unique<juce::DynamicLibrary>();
    if (! library->open (at (id).getFullPathName()))
    {
        why = "That isn't a firmware this computer can run";
        return nullptr;
    }
    const auto get = (runr::Open) library->getFunction (runr::kOpen);
    library.release();
    const auto* file = get ? get() : nullptr;
    if (file && file->fit == runr::kFit) return file;
    why = file ? "That firmware was made for another version of Runr" : "That isn't a firmware";
    return nullptr;
}
}
