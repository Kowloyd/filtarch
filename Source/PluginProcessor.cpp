#include "PluginProcessor.h"
#include "PluginEditor.h"

FilterArchitectProcessor::FilterArchitectProcessor()
    : AudioProcessor (BusesProperties().withInput ("Input", juce::AudioChannelSet::stereo(), true)
                                       .withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      state (*this, nullptr, "FILTER_ARCHITECT", fa::params::createLayout()),
      reader (state)
{
    state.addParameterListener (fa::params::id::quality, this);
}

FilterArchitectProcessor::~FilterArchitectProcessor()
{
    state.removeParameterListener (fa::params::id::quality, this);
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
    engine.setParams (reader.read());
    engine.process (buffer.getArrayOfWritePointers(), getTotalNumInputChannels(), buffer.getNumSamples());
}

void FilterArchitectProcessor::readTransport() noexcept
{
    transport.playing = false;
    if (auto* head = getPlayHead())
        if (const auto pos = head->getPosition())
        {
            if (const auto bpm = pos->getBpm(); bpm && *bpm > 0.0) transport.bpm = *bpm;
            if (const auto ppq = pos->getPpqPosition()) { transport.ppq = *ppq; transport.playing = pos->getIsPlaying(); }
        }
}

// Parametar kvaliteta nije automatizabilan, pa promjena ne dolazi iz audio niti.
void FilterArchitectProcessor::parameterChanged (const juce::String&, float) { updateLatency(); }

void FilterArchitectProcessor::updateLatency()
{
    setLatencySamples (engine.latencySamples (reader.read().oversamplingStages));
}

void FilterArchitectProcessor::getStateInformation (juce::MemoryBlock& dest)
{
    auto tree = state.copyState();
    tree.setProperty ("stateVersion", kStateVersion, nullptr);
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
            state.replaceState (tree);
        }
}

juce::AudioProcessorEditor* FilterArchitectProcessor::createEditor() { return new FilterArchitectEditor (*this); }
juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new FilterArchitectProcessor(); }
