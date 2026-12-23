#pragma once
#include "Parameters/Parameters.h"
#include "Presets/PresetManager.h"
#include "Presets/Randomizer.h"
#include "Presets/SequenceState.h"

class FilterArchitectProcessor final : public juce::AudioProcessor,
                                       private juce::AudioProcessorValueTreeState::Listener,
                                       private juce::Timer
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
    // AU efekat ostaje bez MIDI-ja: sa njim bi se u Logicu pojavio u drugoj grupi plugina.
    bool acceptsMidi() const override { return wrapperType != wrapperType_AudioUnit && wrapperType != wrapperType_AudioUnitv3; }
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

    // Sve ispod se zove sa niti interfejsa.
    void restartGenerative() { generativeRestarts.fetch_add (1, std::memory_order_relaxed); }
    void randomize (bool everything, int pattern);
    void undoRandomize();                            // drugi poziv vraca nasumicnu verziju
    bool canUndoRandomize() const noexcept { return ! beforeRandomize.isEmpty(); }
    bool isLocked (const juce::String& parameterID) const;
    void setLocked (const juce::String& parameterID, bool);

    // MIDI Learn: sljedeci pomjeren kontroler se veze za parametar.
    void learnMidi (const juce::String& parameterID) { learning = parameterID; }
    juce::String learningParameter() const { return learning; }
    int  midiControllerFor (const juce::String& parameterID) const;       // -1 = nema
    void forgetMidi (const juce::String& parameterID);

    void pollMidiControllers();                       // zove tajmer; javno zbog testova

    juce::ValueTree fullState();
    void applyState (juce::ValueTree);
    bool classicView = false;                         // samo izgled, zvuk se ne mijenja

    juce::AudioProcessorValueTreeState state;
    fa::dsp::SequenceStore sequences[2];      // obrasci A i B
    fa::params::Reader reader;
    fa::presets::PresetManager presets;

private:
    void parameterChanged (const juce::String&, float) override;
    void updateLatency();
    void readTransport() noexcept;
    void readMidi (const juce::MidiBuffer&) noexcept;
    void timerCallback() override { pollMidiControllers(); }

    fa::dsp::FilterEngine engine;
    fa::dsp::Transport transport;
    std::atomic<int> restartRequests { 0 };
    std::atomic<int> generativeRestarts { 0 };
    int generativeRestartsDone = 0;
    double note = 60.0;                       // samo audio nit
    std::array<std::atomic<int>, 128> controllers;      // audio nit upisuje, tajmer cita; -1 = bez promjene
    std::array<juce::String, 128> midiMap;
    juce::String learning;
    juce::MemoryBlock beforeRandomize;
    juce::Random random;
    juce::StringArray locked;
    juce::CriticalSection lockedGuard;        // neki hostovi traze stanje sa druge niti; audio nit ovo ne koristi
    int restartsDone = 0;                     // samo audio nit
    static constexpr int kStateVersion = 7;
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (FilterArchitectProcessor)
};
