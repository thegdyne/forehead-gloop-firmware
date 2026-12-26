// One firmware, running: its file, its memory, and a hand on each knob. And the shelf that files are kept on.
#pragma once
#include "../runr/File.h"
#include "../runr/Knob.h"
#include "../runr/board/Board.h"
#include <juce_core/juce_core.h>
#include <functional>
#include <map>
#include <vector>

const runr::File* builtInFirmware();

struct Kind // of firmware
{
    juce::String name;
    std::function<runr::Firmware*()> make;
    std::function<void (runr::Firmware*)> end;
    double perCount = 1; // how far one count from a controller's knob goes
};

struct Unit
{
    Unit (const Kind& k, int newRate, const juce::String& kept) : kind (k), firmware (k.make()), rate (newRate)
    {
        for (auto& k : knobs) k.perCount = kind.perCount;
        firmware->load (kept.toRawUTF8());
        memory.resize (firmware->floatsNeeded (rate));
        firmware->begin (rate, memory.data(), (uint32_t) juce::Random::getSystemRandom().nextInt (0x7fffffff) + 1);
    }
    ~Unit() { kind.end (firmware); }

    juce::String saved() const
    {
        juce::HeapBlock<char> text (1 << 16, true);
        firmware->save (text, 1 << 16);
        return juce::String::fromUTF8 (text);
    }

    const Kind& kind;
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
// A .runr is made for this computer. A .bin is what is flashed to a Gloop, and runs on an imitation of one.
inline juce::File at (const juce::String& id)
{
    const auto place = folder().getChildFile (juce::File::createLegalFileName (id));
    const auto bin = place.getSiblingFile (place.getFileName() + ".bin");
    return bin.existsAsFile() ? bin : place.getSiblingFile (place.getFileName() + ".runr");
}

inline juce::String keep (const juce::File& dropped) // its id, or nothing
{
    juce::MemoryBlock data;
    if (! dropped.loadFileAsData (data) || data.isEmpty()) return {};
    juce::uint64 mark = 14695981039346656037ull;
    for (const auto byte : data) mark = (mark ^ (juce::uint8) byte) * 1099511628211ull;
    const auto id = dropped.getFileNameWithoutExtension() + "-" + juce::String::toHexString ((juce::int64) mark);
    const auto to = folder().getChildFile (juce::File::createLegalFileName (id) + (dropped.hasFileExtension ("bin") ? ".bin" : ".runr"));
    if (to.existsAsFile() || (folder().createDirectory().wasOk() && to.replaceWithData (data.getData(), data.getSize()))) return id;
    return {};
}

inline Kind kindOf (const runr::File& f) { return { f.name, f.make, f.end, 1 }; }

inline juce::String nameOf (const juce::String& id) // Gloop_1_3_0-3f2a... is GLOOP 1.3.0
{
    const auto file = id.upToLastOccurrenceOf ("-", false, false);
    juce::String name;
    for (int i = 0; i < file.length(); ++i)
        name << (file[i] != '_' ? file.substring (i, i + 1) : i && juce::CharacterFunctions::isDigit (file[i - 1]) && juce::CharacterFunctions::isDigit (file[i + 1]) ? "." : " ");
    return name.toUpperCase();
}

// Every kind that has been opened stays, so one can be told from another by where it is. Null and why, if it can't be
inline const Kind* open (const juce::String& id, juce::String& why)
{
    static juce::CriticalSection busy;
    static std::map<juce::String, Kind> known;
    const juce::ScopedLock one (busy);
    if (const auto found = known.find (id); found != known.end()) return &found->second;
    if (id.isEmpty()) return &(known[id] = kindOf (*builtInFirmware()));
    const auto from = at (id);
    if (! from.existsAsFile())
    {
        why = "This project's firmware isn't on this computer: " + nameOf (id);
        return nullptr;
    }
    if (from.hasFileExtension ("bin"))
    {
        auto data = std::make_shared<juce::MemoryBlock>();
        if (! from.loadFileAsData (*data) || ! board::Board::looksRight ((const uint8_t*) data->getData(), data->getSize()))
        {
            why = "That .bin isn't for a Gloop";
            return nullptr;
        }
        return &(known[id] = { nameOf (id), [data] { return (runr::Firmware*) new board::Board ((const uint8_t*) data->getData(), data->getSize()); }, [] (runr::Firmware* f) { delete f; }, 4 }); // 4: a turn of a controller's knob is about a turn of the module's
    }
    auto library = std::make_unique<juce::DynamicLibrary>();
    if (! library->open (from.getFullPathName()))
    {
        why = "That isn't a firmware this computer can run";
        return nullptr;
    }
    const auto get = (runr::Open) library->getFunction (runr::kOpen);
    library.release();
    const auto* file = get ? get() : nullptr;
    if (file && file->fit == runr::kFit) return &(known[id] = kindOf (*file));
    why = file ? "That firmware was made for another version of Runr" : "That isn't a firmware";
    return nullptr;
}
}
