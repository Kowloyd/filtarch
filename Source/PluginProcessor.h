#pragma once
#include "Parameters/Parameters.h"
#include "Presets/SequenceState.h"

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

    const fa::dsp::EngineTelemetry& telemetry() const noexcept { return engine.telemetry(); }
    const fa::dsp::SpectrumTelemetry& spectrum() const noexcept { return engine.spectrum(); }

    juce::AudioProcessorValueTreeState state;
    fa::dsp::SequenceStore sequences[2];      // obrasci A i B
    fa::params::Reader reader;

private:
    void parameterChanged (const juce::String&, float) override;
    void updateLatency();
    void readTransport() noexcept;

    fa::dsp::FilterEngine engine;
    fa::dsp::Transport transport;
    std::atomic<int> restartRequests { 0 };
    int restartsDone = 0;                     // samo audio nit
    static constexpr int kStateVersion = 5;
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (FilterArchitectProcessor)
};
