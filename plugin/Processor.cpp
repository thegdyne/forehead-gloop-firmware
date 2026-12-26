#include "Processor.h"
#include "Editor.h"

static juce::AudioProcessorValueTreeState::ParameterLayout layout()
{
    juce::AudioProcessorValueTreeState::ParameterLayout all;
    juce::StringArray kinds;
    for (auto* n : runr::Signals::names) kinds.add (n);
    for (int i = 1; i <= 4; ++i)
        all.add (std::make_unique<juce::AudioParameterFloat> (juce::ParameterID { "pot" + juce::String (i), 1 }, "Pot " + juce::String (i), 0.f, 1.f, i == 1 ? .5f : 0.f));
    for (int i = 1; i <= 4; ++i)
        all.add (std::make_unique<juce::AudioParameterChoice> (juce::ParameterID { "jack" + juce::String (i), 1 }, "Jack " + juce::String (i) + " Test Signal", kinds, 0));
    juce::StringArray channels { "Any MIDI channel" };
    for (int i = 1; i <= 16; ++i) channels.add ("MIDI channel " + juce::String (i));
    all.add (std::make_unique<juce::AudioParameterChoice> (juce::ParameterID { "channel", 1 }, "MIDI Channel", channels, 0, juce::AudioParameterChoiceAttributes().withAutomatable (false)));
    return all;
}

Processor::Processor()
    : AudioProcessor (BusesProperties().withInput ("Input", juce::AudioChannelSet::stereo(), true).withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      parameters (*this, nullptr, "GloopFirmwareRunr", layout()),
      kind (shelf::open ({}, trouble))
{
    for (int i = 0; i < 4; ++i)
    {
        const juce::String n (i + 1);
        pots[i] = parameters.getParameter ("pot" + n);
        jacks[i] = parameters.getParameter ("jack" + n);
        jackKinds[i] = parameters.getRawParameterValue ("jack" + n);
    }
    channel = parameters.getRawParameterValue ("channel");
   #if RUNR_LOG
    logger = std::make_unique<juce::FileLogger> (juce::File::getSpecialLocation (juce::File::userHomeDirectory).getChildFile ("Downloads").getChildFile ("runr-log.txt"),
                                                 "Gloop Firmware Runr play test", 0);
   #endif
    startTimer (10);
}

Processor::~Processor() { stopTimer(); }

void Processor::log (const juce::String& s)
{
   #if RUNR_LOG
    logger->logMessage (juce::Time::getCurrentTime().toString (false, true, true, true) + "." + juce::String (juce::Time::currentTimeMillis() % 1000).paddedLeft ('0', 3) + "  " + s);
   #else
    juce::ignoreUnused (s);
   #endif
}

bool Processor::isBusesLayoutSupported (const BusesLayout& l) const
{
    const auto in = l.getMainInputChannelSet();
    return l.getMainOutputChannelSet() == juce::AudioChannelSet::stereo() && (in == juce::AudioChannelSet::mono() || in == juce::AudioChannelSet::stereo());
}

// ---- the firmware

void Processor::prepareToPlay (double rate, int)
{
    const juce::ScopedLock hold (building);
    sampleRate = rate;
    const int wanted = juce::roundToInt (rate);
    if (unit && wanted == unitRate) return; // keeps the loop
    unitRate = wanted;
    fit (*kind, unit ? unit->saved() : kept);
    log ("sample rate " + juce::String (wanted));
}

void Processor::fit (const Kind& f, const juce::String& settings)
{
    kind = &f;
    kept = settings;
    if (! unitRate) return; // the sound hasn't started. prepareToPlay does it
    auto made = std::make_unique<Unit> (f, unitRate, settings);
    for (int i = 0; i < 4; ++i) made->firmware->pot (i, sent[i] = pots[i]->getValue());
    const juce::ScopedLock quiet (getCallbackLock()); // between two blocks of sound
    std::swap (unit, made);
}

juce::String Processor::drop (const juce::File& dropped)
{
    const auto next = shelf::keep (dropped);
    if (next.isEmpty()) return "Couldn't read that file";
    juce::String why;
    const auto* f = shelf::open (next, why);
    if (! f) return why;
    const juce::ScopedLock hold (building);
    const bool same = f->name == kind->name; // a newer make of the same one keeps its settings
    fit (*f, same ? unit ? unit->saved() : kept : juce::String());
    id = next;
    trouble = lostId = lostKept = {};
    log ("firmware in: " + next);
    return {};
}

void Processor::takeOut()
{
    const juce::ScopedLock hold (building);
    fit (*shelf::open ({}, trouble), {});
    id = trouble = lostId = lostKept = {};
    log ("firmware in: the one it came with");
}

juce::String Processor::firmwareName()
{
    const juce::ScopedLock hold (building);
    return kind->name;
}

// ---- sound

void Processor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midi)
{
    const juce::ScopedNoDenormals quick;
    const int only = juce::roundToInt (channel->load());
    for (const auto m : midi)
        if (const auto message = m.getMessage(); message.isController() && (! only || message.getChannel() == only))
        {
            const auto at = incoming.write (1);
            at.forEach ([&] (int k) { messages[(size_t) k] = { (uint8_t) message.getControllerNumber(), (uint8_t) message.getControllerValue() }; });
        }
    midi.clear();

    const int total = buffer.getNumSamples(), channels = getMainBusNumInputChannels();
    if (! unit || buffer.getNumChannels() < 2)
    {
        buffer.clear();
        return;
    }
    int kinds[4];
    for (int j = 0; j < 4; ++j) kinds[j] = juce::jlimit (0, runr::Signals::count - 1, juce::roundToInt (jackKinds[j]->load()));
    for (int done = 0; done < total;)
    {
        const int n = juce::jmin (chunk, total - done);
        juce::FloatVectorOperations::copy (mono, buffer.getReadPointer (0, done), n);
        if (channels > 1)
        {
            juce::FloatVectorOperations::add (mono, buffer.getReadPointer (1, done), n); // the module's input is mono
            juce::FloatVectorOperations::multiply (mono, .5f, n);
        }
        for (int i = 0; i < n; i += runr::kJackEvery)
            signals.next (juce::jmin (runr::kJackEvery, n - i) / sampleRate, kinds, jackValues + i / runr::kJackEvery * 4);
        unit->firmware->play (mono, outA, outB, n, jackValues);
        buffer.copyFrom (0, done, outA, n);
        buffer.copyFrom (1, done, outB, n);
        done += n;
    }
}

// ---- controls and screen

void Processor::obey (int number, int value, double ms)
{
    auto& f = *unit->firmware;
    const bool down = value > 63;
    const auto one = [&] (int first) { return number >= first && number < first + 4 ? number - first : -1; };
    if (const int k = one (cc::knob); k >= 0) unit->knobs[k].count (value < 64 ? value : value - 128);
    else if (const int p = one (cc::press); p >= 0) { if (down) unit->knobs[p].press(); }
    else if (const int v = one (cc::pot); v >= 0)
    {
        pots[v]->beginChangeGesture();
        pots[v]->setValueNotifyingHost ((float) value / 127.f);
        pots[v]->endChangeGesture();
    }
    else if (number == cc::record) f.record (down, ms);
    else if (number == cc::clear) f.clear (down, ms);
    else if (number == cc::setup) f.setup (down, ms);
    else return;
    log ("CC " + juce::String (number) + " = " + juce::String (value));
}

void Processor::tick (double ms)
{
    const juce::ScopedLock hold (building);
    if (! unit) return;
    auto& f = *unit->firmware;
    {
        const auto at = incoming.read (incoming.getNumReady());
        at.forEach ([&] (int k) { obey (messages[(size_t) k].number, messages[(size_t) k].value, ms); });
    }
    for (int i = 0; i < 4; ++i)
    {
        if (const float v = pots[i]->getValue(); ! juce::exactlyEqual (v, sent[i])) f.pot (i, sent[i] = v);
        f.patched (i, jackKinds[i]->load() > .5f);
        auto& knob = unit->knobs[i];
        const double was = knob.angle;
        knob.tick (f, i, ms);
        angles[i] += knob.angle - was;
    }
    f.tick (ms);
    if (ms - lastPicture < 30) return;
    lastPicture = ms;
    std::memcpy (screen.data(), f.draw (ms), screen.size());
    lights = f.lights();

   #if RUNR_LOG
    char line[2048] = {};
    f.describe (line, sizeof (line));
    if (const auto now = juce::String::fromUTF8 (line); now != lastState)
    {
        lastState = now;
        log (now);
    }
   #endif
}

// ---- saving

void Processor::getStateInformation (juce::MemoryBlock& out)
{
    auto state = parameters.copyState();
    juce::ValueTree inside ("FIRMWARE");
    {
        const juce::ScopedLock hold (building);
        const bool lost = lostId.isNotEmpty();
        inside.setProperty ("file", lost ? lostId : id, nullptr);
        inside.setProperty ("settings", lost ? lostKept : unit ? unit->saved() : kept, nullptr);
    }
    state.removeChild (state.getChildWithName ("FIRMWARE"), nullptr);
    state.appendChild (inside, nullptr);
    if (const auto xml = state.createXml()) copyXmlToBinary (*xml, out);
}

void Processor::setStateInformation (const void* data, int size)
{
    const auto xml = getXmlFromBinary (data, size);
    if (! xml || ! xml->hasTagName (parameters.state.getType())) return;
    const auto state = juce::ValueTree::fromXml (*xml);
    parameters.replaceState (state);
    const auto inside = state.getChildWithName ("FIRMWARE");
    if (! inside.isValid()) return;

    const juce::ScopedLock hold (building);
    const auto wanted = inside.getProperty ("file").toString(), settings = inside.getProperty ("settings").toString();
    trouble = lostId = lostKept = {};
    const auto* f = shelf::open (wanted, trouble);
    if (! f)
    {
        lostId = wanted;
        lostKept = settings;
        id = {};
        fit (*shelf::open ({}, trouble), {});
        return;
    }
    id = wanted;
    if (f == kind && unit) unit->firmware->load (settings.toRawUTF8()); // it is in already, so what is recorded stays
    else fit (*f, settings);
}

juce::AudioProcessorEditor* Processor::createEditor() { return new Editor (*this); }

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new Processor(); }
