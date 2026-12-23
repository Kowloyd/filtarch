#pragma once
#include "Parameters/Parameters.h"

class FilterArchitectProcessor final : public juce::AudioProcessor,
                                       private juce::AudioProcessorValueTreeState::Listener
{
public:
    FilterArchitectProcessor();
    ~FilterArchitectProcessor() override;

    void prepareToPlay (double sampleRate, int) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout&) const override;
    using AudioProcessor::processBlock;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }
    const juce::String getName() const override { return JucePlugin_Name; }
    bool acceptsMidi() const override { return false; }
    bool producesMidi() const override { return false; }
    double getTailLengthSeconds() const override { return 2.0; }
    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram (int) override {}
    const juce::String getProgramName (int) override { return "Default"; }
    void changeProgramName (int, const juce::String&) override {}
    juce::AudioProcessorParameter* getBypassParameter() const override { return state.getParameter (fa::params::id::bypass); }

    void getStateInformation (juce::MemoryBlock&) override;
    void setStateInformation (const void*, int) override;

    juce::AudioProcessorValueTreeState state;
    fa::params::Reader reader;

private:
    void parameterChanged (const juce::String&, float) override;
    void updateLatency();

    fa::dsp::FilterEngine engine;
    static constexpr int kStateVersion = 1;
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (FilterArchitectProcessor)
};
