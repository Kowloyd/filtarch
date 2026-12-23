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
    engine.setParams (reader.read());
    engine.process (buffer.getArrayOfWritePointers(), getTotalNumInputChannels(), buffer.getNumSamples());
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
            state.replaceState (juce::ValueTree::fromXml (*xml));
}

juce::AudioProcessorEditor* FilterArchitectProcessor::createEditor() { return new FilterArchitectEditor (*this); }
juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new FilterArchitectProcessor(); }
