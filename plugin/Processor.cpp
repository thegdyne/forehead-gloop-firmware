#include "Processor.h"
#include "Editor.h"

using namespace forehead;
using forehead::Colour;

static juce::AudioProcessorValueTreeState::ParameterLayout layout()
{
    juce::AudioProcessorValueTreeState::ParameterLayout all;
    const float volumes[] = { .5f, 0, 0, 0 };
    juce::StringArray kinds;
    for (auto* n : Signals::names) kinds.add (n);
    for (int i = 0; i < 4; ++i)
    {
        const juce::String n (i + 1);
        all.add (std::make_unique<juce::AudioParameterFloat> (juce::ParameterID { "volume" + n, 1 }, "Head " + n + " Volume", 0.f, 1.f, volumes[i]));
    }
    for (int i = 0; i < 4; ++i)
    {
        const juce::String n (i + 1);
        all.add (std::make_unique<juce::AudioParameterChoice> (juce::ParameterID { "jack" + n, 1 }, "Jack " + n + " Test Signal", kinds, 0));
    }
    juce::StringArray channels { "Any MIDI channel" };
    for (int i = 1; i <= 16; ++i) channels.add ("MIDI channel " + juce::String (i));
    all.add (std::make_unique<juce::AudioParameterChoice> (juce::ParameterID { "channel", 1 }, "MIDI Channel", channels, 0, juce::AudioParameterChoiceAttributes().withAutomatable (false)));
    return all;
}

Processor::Processor()
    : AudioProcessor (BusesProperties().withInput ("Input", juce::AudioChannelSet::stereo(), true).withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      parameters (*this, nullptr, "ForeHeadGloop", layout())
{
    for (int i = 0; i < 4; ++i)
    {
        const juce::String n (i + 1);
        volumes[i] = parameters.getParameter ("volume" + n);
        jacks[i] = parameters.getParameter ("jack" + n);
        jackKinds[i] = parameters.getRawParameterValue ("jack" + n);
    }
    channel = parameters.getRawParameterValue ("channel");
   #if FOREHEAD_LOG
    logger = std::make_unique<juce::FileLogger> (juce::File::getSpecialLocation (juce::File::userDesktopDirectory).getChildFile ("forehead-gloop-log.txt"),
                                                 "ForeHead Gloop play test", 0);
   #endif
    startTimer (10);
}

Processor::~Processor() { stopTimer(); }

void Processor::log (const juce::String& s)
{
   #if FOREHEAD_LOG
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

void Processor::prepareToPlay (double rate, int)
{
    const juce::ScopedLock hold (building);
    sampleRate = rate;
    const int wanted = juce::roundToInt (rate);
    if (unit && wanted == unitRate) return; // keeps the loop
    unit.reset();
    auto made = std::make_unique<Unit>();
    made->memory.resize (Looper::floatsNeeded (wanted, seconds));
    made->looper.init (wanted, seconds, made->memory.data(), made->effects, (uint32_t) juce::Random::getSystemRandom().nextInt (0x7fffffff) + 1);
    for (int i = 0; i < 4; ++i) made->sent[i] = volumes[i]->getValue();
    made->panel.begin (settings, made->sent);
    unit = std::move (made);
    unitRate = wanted;
    log ("sample rate " + juce::String (wanted));
}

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
    for (int j = 0; j < 4; ++j) kinds[j] = juce::jlimit (0, Signals::count - 1, juce::roundToInt (jackKinds[j]->load()));
    for (int done = 0; done < total;)
    {
        const int n = juce::jmin (chunk, total - done);
        juce::FloatVectorOperations::copy (mono, buffer.getReadPointer (0, done), n);
        if (channels > 1)
        {
            juce::FloatVectorOperations::add (mono, buffer.getReadPointer (1, done), n); // the module's input is mono
            juce::FloatVectorOperations::multiply (mono, .5f, n);
        }
        for (int i = 0; i < n; i += Looper::kEvery)
            signals.next (juce::jmin (Looper::kEvery, n - i) / sampleRate, kinds, jackValues + i / Looper::kEvery * 4);
        unit->looper.process (mono, outA, outB, n, jackValues);
        buffer.copyFrom (0, done, outA, n);
        buffer.copyFrom (1, done, outB, n);
        done += n;
    }
}

void Processor::obey (int number, int value, double ms)
{
    auto& panel = unit->panel;
    const auto one = [&] (int first) { return number >= first && number < first + 4 ? number - first : -1; };
    if (const int k = one (cc::knob); k >= 0) unit->knobs[k].count (value < 64 ? value : value - 128);
    else if (const int p = one (cc::press); p >= 0) { if (value > 63) unit->knobs[p].press(); }
    else if (const int v = one (cc::volume); v >= 0)
    {
        volumes[v]->beginChangeGesture();
        volumes[v]->setValueNotifyingHost ((float) value / 127.f);
        volumes[v]->endChangeGesture();
    }
    else if (number == cc::record) { if (value > 63) panel.record(); }
    else if (number == cc::clear) panel.clear (value > 63, ms);
    else if (number == cc::setup) { if (value > 63) panel.setup (ms); }
    else return;
    log ("CC " + juce::String (number) + " = " + juce::String (value));
}

void Processor::tick (double ms)
{
    const juce::ScopedLock hold (building);
    if (! unit) return;
    auto& panel = unit->panel;
    {
        const auto at = incoming.read (incoming.getNumReady());
        at.forEach ([&] (int k) { obey (messages[(size_t) k].number, messages[(size_t) k].value, ms); });
    }
    for (int i = 0; i < 4; ++i)
    {
        if (const float v = volumes[i]->getValue(); ! juce::exactlyEqual (v, unit->sent[i]))
        {
            unit->sent[i] = v;
            panel.volume (i, v);
        }
        panel.patched (i, jackKinds[i]->load() > .5f);
        const double was = unit->knobs[i].angle;
        unit->knobs[i].tick (panel, i, ms);
        angles[i] += unit->knobs[i].angle - was;
    }
    panel.tick (ms);
    if (panel.settingsChanged()) settings = panel.settings();
    if (ms - lastPicture < 30) return;
    lastPicture = ms;
    const auto* dots = panel.draw (ms);
    bool changed = std::memcmp (dots, screen.data(), screen.size()) != 0 || recordLamp != panel.recordLamp() || inSetup != panel.inSetup();
    std::memcpy (screen.data(), dots, screen.size());
    recordLamp = panel.recordLamp();
    inSetup = panel.inSetup();
    for (int i = 0; i < 4; ++i)
    {
        changed = changed || lamps[i] != panel.lamp (i);
        lamps[i] = panel.lamp (i);
    }
    if (changed) ++pictures;

   #if FOREHEAD_LOG
    static const char* const steps[] = { "position", "size", "pitch", "direction" };
    static const char* const pages[] = { "playing", "jacks", "outputs", "colour", "space" };
    const auto& s = panel.state();
    juce::String now;
    now << pages[panel.pageNow()] << ", " << steps[panel.stepNow()] << (s.rec ? ", RECORDING" : s.waiting ? ", WAITING" : s.total > 0 ? ", LOOPING " + juce::String (s.total / unitRate, 2) + " s" : ", EMPTY");
    if (*s.note) now << ", says " << s.note;
    if (s.total > 0 && ! s.rec)
        for (int i = 0; i < 4; ++i)
            now << " | " << i + 1 << ": " << juce::String (panel.headSet (i).pos * s.total / unitRate, 3) << " s, " << juce::String (panel.headSet (i).z * s.total / unitRate, 3) << " s, " << panel.headSet (i).pitch << (panel.headSet (i).back ? ", back" : "") << (s.heads[i].playing ? "" : ", waits")
                << ", " << Colour::names[panel.effectNow (0)] << " " << juce::String (panel.headSet (i).colour, 2) << ", " << Space::names[panel.effectNow (1)] << " " << juce::String (panel.headSet (i).space, 2);
    if (now != lastState)
    {
        lastState = now;
        log (now);
    }
   #endif
}

void Processor::getStateInformation (juce::MemoryBlock& out)
{
    auto state = parameters.copyState();
    juce::ValueTree setup ("SETUP");
    {
        const juce::ScopedLock hold (building);
        for (int i = 0; i < 4; ++i)
        {
            const juce::String n (i + 1);
            setup.setProperty ("output" + n, settings.pan[i], nullptr);
            setup.setProperty ("amount" + n, settings.amount[i], nullptr);
            setup.setProperty ("job" + n, (int) settings.to[i], nullptr);
        }
    }
    state.removeChild (state.getChildWithName ("SETUP"), nullptr);
    state.appendChild (setup, nullptr);
    if (const auto xml = state.createXml()) copyXmlToBinary (*xml, out);
}

void Processor::setStateInformation (const void* data, int size)
{
    const auto xml = getXmlFromBinary (data, size);
    if (! xml || ! xml->hasTagName (parameters.state.getType())) return;
    const auto state = juce::ValueTree::fromXml (*xml);
    if (const auto setup = state.getChildWithName ("SETUP"); setup.isValid())
    {
        const juce::ScopedLock hold (building);
        for (int i = 0; i < 4; ++i)
        {
            const juce::String n (i + 1);
            const auto number = [&] (const juce::String& name, double otherwise) {
                const double v = setup.getProperty (name, otherwise);
                return std::isfinite (v) ? juce::jlimit (-1., 1., v) : otherwise;
            };
            settings.pan[i] = number ("output" + n, settings.pan[i]);
            settings.amount[i] = number ("amount" + n, settings.amount[i]);
            const int before = juce::jlimit (0, 3, (int) setup.getProperty ("moves" + n, 0)); // saved by the first version, which had four
            settings.to[i] = (Target) juce::jlimit (0, (int) Target::count - 1, (int) setup.getProperty ("job" + n, before == 3 ? (int) Target::vol : before));
        }
        if (unit) unit->panel.use (settings);
    }
    parameters.replaceState (state);
}

juce::AudioProcessorEditor* Processor::createEditor() { return new Editor (*this); }

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new Processor(); }
