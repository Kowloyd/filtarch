#include "PluginProcessor.h"
#include "PluginEditor.h"

FilterArchitectProcessor::FilterArchitectProcessor()
    : AudioProcessor (BusesProperties().withInput ("Input", juce::AudioChannelSet::stereo(), true)
                                       .withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      state (*this, nullptr, "FILTER_ARCHITECT", fa::params::createLayout()),
      reader (state)
{
    engine.setSequences (&sequences[0], &sequences[1]);
    state.addParameterListener (fa::params::id::quality, this);
    state.addParameterListener (fa::params::id::seqReset, this);
}

FilterArchitectProcessor::~FilterArchitectProcessor()
{
    state.removeParameterListener (fa::params::id::quality, this);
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

void FilterArchitectProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer&)
{
    const juce::ScopedNoDenormals noDenormals;
    readTransport();
    engine.setTransport (transport);
    if (const int wanted = restartRequests.load (std::memory_order_relaxed); wanted != restartsDone)
    {
        restartsDone = wanted;
        engine.restartSequence();
    }
    engine.setParams (reader.read());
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

// Kvalitet nije automatizabilan, pa ne dolazi iz audio niti. Reset moze doci, i zato samo uvecava brojac.
void FilterArchitectProcessor::parameterChanged (const juce::String& parameterID, float newValue)
{
    if (parameterID == fa::params::id::quality) updateLatency();
    else if (newValue > 0.5f) restartRequests.fetch_add (1, std::memory_order_relaxed);
}

void FilterArchitectProcessor::updateLatency()
{
    setLatencySamples (engine.latencySamples (reader.read().oversamplingStages));
}

void FilterArchitectProcessor::getStateInformation (juce::MemoryBlock& dest)
{
    auto tree = state.copyState();
    tree.setProperty ("stateVersion", kStateVersion, nullptr);
    fa::presets::writeSequences (tree, sequences);
    if (const auto xml = tree.createXml()) copyXmlToBinary (*xml, dest);
}

void FilterArchitectProcessor::setStateInformation (const void* data, int size)
{
    if (const auto xml = getXmlFromBinary (data, size))
        if (xml->hasTagName (state.state.getType()))
        {
            auto tree = juce::ValueTree::fromXml (*xml);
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
            fa::presets::readSequences (tree, sequences);   // projekti do 0.4 nemaju obrasce: dobijaju prazne
            state.replaceState (tree);
        }
}

juce::AudioProcessorEditor* FilterArchitectProcessor::createEditor() { return new FilterArchitectEditor (*this); }
juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new FilterArchitectProcessor(); }
