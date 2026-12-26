// The versions of the original firmware, from where Cutlasses publish them: github.com/cutlasses/GloopResources.
// Nothing of theirs comes with Runr. It is fetched when it is asked for, and kept on this computer.
#pragma once
#include <juce_events/juce_events.h>

namespace cutlasses
{
struct Version { juce::String name, path; };

inline juce::MemoryBlock fetch (const juce::String& address)
{
    juce::MemoryBlock data;
    const auto options = juce::URL::InputStreamOptions (juce::URL::ParameterHandling::inAddress).withConnectionTimeoutMs (15000).withExtraHeaders ("User-Agent: Gloop-Firmware-Runr");
    int status = 0;
    if (auto in = juce::URL (address).createInputStream (options.withStatusCode (&status)); in && status == 200) in->readIntoMemoryBlock (data);
    return data;
}

// The newest first. Not the ones for a prototype, which is wired differently
inline std::vector<Version> list (const juce::String& text)
{
    std::vector<Version> all;
    const auto answer = juce::JSON::parse (text);
    if (const auto* tree = answer["tree"].getArray())
        for (const auto& t : *tree)
        {
            const auto path = t["path"].toString();
            if (path.startsWith ("firmware/") && path.endsWithIgnoreCase (".bin") && ! path.containsIgnoreCase ("prototype")) all.push_back ({ path.fromLastOccurrenceOf ("/", false, false), path });
        }
    std::sort (all.begin(), all.end(), [] (const auto& a, const auto& b) { return a.name.compareNatural (b.name) > 0; });
    return all;
}
inline std::vector<Version> list() { return list (fetch ("https://api.github.com/repos/cutlasses/GloopResources/git/trees/main?recursive=1").toString()); }

inline juce::File get (const Version& v) // nothing, if it didn't come
{
    const auto data = fetch ("https://raw.githubusercontent.com/cutlasses/GloopResources/main/" + v.path);
    const auto to = juce::File::getSpecialLocation (juce::File::tempDirectory).getChildFile (juce::File::createLegalFileName (v.name));
    return data.getSize() > 1024 && to.replaceWithData (data.getData(), data.getSize()) ? to : juce::File();
}
}
