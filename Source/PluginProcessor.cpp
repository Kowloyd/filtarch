#include "PluginProcessor.h"
#include "PluginEditor.h"

FilterArchitectProcessor::FilterArchitectProcessor()
    : AudioProcessor (BusesProperties().withInput ("Input", juce::AudioChannelSet::stereo(), true)
                                       .withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      state (*this, nullptr, "FILTER_ARCHITECT", fa::params::createLayout()),
      reader (state),
      presets (state, sequences, { [this] { return fullState(); }, [this] (juce::ValueTree t)
      {
          // Zakljucana dugmad i MIDI veze pripadaju korisniku, ne presetu.
          const auto now = fullState();
          for (const auto* key : { "locked", "midiMap" }) t.setProperty (key, now.getProperty (key), nullptr);
          applyState (t);
      } })
{
    for (auto& c : controllers) c.store (-1);
    startTimerHz (60);
    engine.setSequences (&sequences[0], &sequences[1]);
    for (auto* p : { fa::params::id::quality, fa::params::id::specOn, fa::params::id::specSize }) state.addParameterListener (p, this);
    state.addParameterListener (fa::params::id::seqReset, this);
}

FilterArchitectProcessor::~FilterArchitectProcessor()
{
    stopTimer();
    for (auto* p : { fa::params::id::quality, fa::params::id::specOn, fa::params::id::specSize }) state.removeParameterListener (p, this);
    state.removeParameterListener (fa::params::id::seqReset, this);
}

void FilterArchitectProcessor::prepareToPlay (double sampleRate, int)
{
    engine.prepare (sampleRate, reader.read());
    updateLatency();
}

bool FilterArchitectProcessor::isBusesLayoutSupported (const BusesLayout& l) const
{
    const auto in = l.getMainInputChannelSet();
    return in == l.getMainOutputChannelSet()
        && (in == juce::AudioChannelSet::mono() || in == juce::AudioChannelSet::stereo());
}

void FilterArchitectProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midi)
{
    const juce::ScopedNoDenormals noDenormals;
    readTransport();
    readMidi (midi);
    engine.setTransport (transport);
    if (const int wanted = restartRequests.load (std::memory_order_relaxed); wanted != restartsDone)
    {
        restartsDone = wanted;
        engine.restartSequence();
    }
    if (const int wanted = generativeRestarts.load (std::memory_order_relaxed); wanted != generativeRestartsDone)
    {
        generativeRestartsDone = wanted;
        engine.restartGenerative();
    }
    auto params = reader.read();
    params.note = note;
    engine.setParams (params);
    engine.process (buffer.getArrayOfWritePointers(), getTotalNumInputChannels(), buffer.getNumSamples());
}

void FilterArchitectProcessor::readTransport() noexcept
{
    transport.playing = transport.available = false;
    if (auto* head = getPlayHead())
        if (const auto pos = head->getPosition())
        {
            if (const auto bpm = pos->getBpm(); bpm && *bpm > 0.0) transport.bpm = *bpm;
            if (const auto ppq = pos->getPpqPosition()) { transport.ppq = *ppq; transport.available = true; transport.playing = pos->getIsPlaying(); }
        }
}

// Parametri koji mijenjaju latenciju nisu automatizabilni, pa ne dolaze iz audio niti. Reset moze doci, i zato samo uvecava brojac.
void FilterArchitectProcessor::parameterChanged (const juce::String& parameterID, float newValue)
{
    if (parameterID != fa::params::id::seqReset) updateLatency();
    else if (newValue > 0.5f) restartRequests.fetch_add (1, std::memory_order_relaxed);
}

void FilterArchitectProcessor::updateLatency()
{
    setLatencySamples (engine.latencySamples (reader.read()));
}

void FilterArchitectProcessor::readMidi (const juce::MidiBuffer& midi) noexcept
{
    for (const auto meta : midi)
    {
        const auto* d = meta.data;
        if (meta.numBytes < 3) continue;
        const int kind = d[0] & 0xf0;
        if (kind == 0x90 && d[2] > 0) note = d[1];
        else if (kind == 0xb0 && d[1] < 120)      // 120 i vise su poruke tipa "sve note iskljuci"
            controllers[(size_t) d[1]].store (d[2] & 0x7f, std::memory_order_relaxed);
    }
}

// MIDI kontroleri mijenjaju parametre sa niti interfejsa, kao da je korisnik pomjerio dugme.
void FilterArchitectProcessor::pollMidiControllers()
{
    for (size_t cc = 0; cc < controllers.size(); ++cc)
    {
        const int value = controllers[cc].exchange (-1, std::memory_order_relaxed);
        if (value < 0) continue;
        const juce::ScopedLock guard (lockedGuard);
        if (learning.isNotEmpty())
        {
            forgetMidi (learning);
            midiMap[cc] = learning;
            learning.clear();
        }
        if (auto* p = state.getParameter (midiMap[cc])) 
        {
            p->beginChangeGesture();
            p->setValueNotifyingHost ((float) value / 127.0f);
            p->endChangeGesture();
        }
    }
}

int FilterArchitectProcessor::midiControllerFor (const juce::String& parameterID) const
{
    const juce::ScopedLock guard (lockedGuard);
    for (size_t cc = 0; cc < midiMap.size(); ++cc) if (midiMap[cc] == parameterID) return (int) cc;
    return -1;
}

void FilterArchitectProcessor::forgetMidi (const juce::String& parameterID)
{
    const juce::ScopedLock guard (lockedGuard);
    for (auto& m : midiMap) if (m == parameterID) m.clear();
}

juce::ValueTree FilterArchitectProcessor::fullState()
{
    auto tree = state.copyState();
    tree.setProperty ("stateVersion", kStateVersion, nullptr);
    tree.setProperty ("classicView", classicView, nullptr);
    fa::presets::writeSequences (tree, sequences);
    const juce::ScopedLock guard (lockedGuard);
    juce::StringArray map;
    for (size_t cc = 0; cc < midiMap.size(); ++cc) if (midiMap[cc].isNotEmpty()) map.add (juce::String ((int) cc) + ":" + midiMap[cc]);
    tree.setProperty ("midiMap", map.joinIntoString (" "), nullptr);
    tree.setProperty ("locked", locked.joinIntoString (" "), nullptr);
    return tree;
}

void FilterArchitectProcessor::applyState (juce::ValueTree tree)
{
    // Do verzije 0.3 filter B je dijelio odziv sa filterom A. Prenosimo ga, da stari projekti zvuce isto.
    if ((int) tree.getProperty ("stateVersion", 1) < 2)
    {
        const auto a = tree.getChildWithProperty ("id", fa::params::id::response);
        if (a.isValid() && ! tree.getChildWithProperty ("id", fa::params::id::responseB).isValid())
        {
            juce::ValueTree b ("PARAM");
            b.setProperty ("id", fa::params::id::responseB, nullptr);
            b.setProperty ("value", a.getProperty ("value"), nullptr);
            tree.appendChild (b, nullptr);
        }
    }
    {
        const juce::ScopedLock guard (lockedGuard);
        locked = juce::StringArray::fromTokens (tree.getProperty ("locked").toString(), " ", "");
        for (auto& m : midiMap) m.clear();
        for (const auto& pair : juce::StringArray::fromTokens (tree.getProperty ("midiMap").toString(), " ", ""))
            if (const int cc = pair.upToFirstOccurrenceOf (":", false, false).getIntValue(); juce::isPositiveAndBelow (cc, 128) && pair.containsChar (':'))
                midiMap[(size_t) cc] = pair.fromFirstOccurrenceOf (":", false, false);
    }

    fa::presets::readSequences (tree, sequences);   // projekti do 0.4 nemaju obrasce: dobijaju prazne
    state.replaceState (tree);
}

void FilterArchitectProcessor::getStateInformation (juce::MemoryBlock& dest)
{
    auto tree = fullState();
    presets.writeLabel (tree);
    if (const auto xml = tree.createXml()) copyXmlToBinary (*xml, dest);
}

void FilterArchitectProcessor::setStateInformation (const void* data, int size)
{
    const auto xml = getXmlFromBinary (data, size);
    if (xml == nullptr || ! xml->hasTagName (state.state.getType())) return;
    const auto tree = juce::ValueTree::fromXml (*xml);
    classicView = (bool) tree.getProperty ("classicView", false);
    applyState (tree);
    presets.readLabel (tree);
}

bool FilterArchitectProcessor::isLocked (const juce::String& parameterID) const
{
    const juce::ScopedLock guard (lockedGuard);
    return locked.contains (parameterID);
}

void FilterArchitectProcessor::setLocked (const juce::String& parameterID, bool shouldLock)
{
    {
        const juce::ScopedLock guard (lockedGuard);
        if (shouldLock) locked.addIfNotAlreadyThere (parameterID); else locked.removeString (parameterID);
    }
    updateHostDisplay (ChangeDetails().withNonParameterStateChanged (true));
}

void FilterArchitectProcessor::randomize (bool everything, int pattern)
{
    beforeRandomize.reset();
    getStateInformation (beforeRandomize);

    namespace id = fa::params::id;
    fa::presets::RandomizeOptions o;
    o.everything = everything;
    o.intensity = state.getRawParameterValue (id::rndIntensity)->load();
    o.range = state.getRawParameterValue (id::rndRange)->load();
    for (int i = 0; i < fa::presets::kNumRandomGroups; ++i)
        o.groups[(size_t) i] = state.getRawParameterValue (id::randomGroup (i))->load() > 0.5f;
    {
        const juce::ScopedLock guard (lockedGuard);
        o.locked = locked;
    }
    fa::presets::randomize (state, sequences[juce::jlimit (0, 1, pattern)], o, random);
}

void FilterArchitectProcessor::undoRandomize()
{
    if (beforeRandomize.isEmpty()) return;
    juce::MemoryBlock now;
    getStateInformation (now);
    setStateInformation (beforeRandomize.getData(), (int) beforeRandomize.getSize());
    beforeRandomize = now;
}

juce::AudioProcessorEditor* FilterArchitectProcessor::createEditor() { return new FilterArchitectEditor (*this); }
juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new FilterArchitectProcessor(); }
