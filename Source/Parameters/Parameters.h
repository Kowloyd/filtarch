#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include "../DSP/FilterEngine.h"

namespace fa::params
{
// Stabilni ID-ovi. Ne mijenjati i ne brisati; novi parametri dobijaju veci versionHint.
namespace id
{
inline constexpr auto modelA = "filter_model_a", modelB = "filter_model_b", blend = "filter_blend",
    cutoff = "filter_cutoff", resonance = "filter_resonance", drive = "filter_drive",
    response = "filter_response", slope = "filter_slope", input = "input_gain", output = "output_gain",
    routing = "filter_routing", offsetB = "filter_b_offset", responseB = "filter_b_response",
    lfo2Link = "lfo2_link",
    mix = "mix", quality = "quality", bypass = "bypass";

// "lfo1_rate" ... "lfo2_unipolar"; "mod1_source" ... "mod8_scale"
inline juce::String lfo (int index, const char* name) { return "lfo" + juce::String (index + 1) + "_" + name; }
inline juce::String mod (int slot, const char* name)  { return "mod" + juce::String (slot + 1) + "_" + name; }
}

juce::AudioProcessorValueTreeState::ParameterLayout createLayout();
const juce::StringArray& modelNames();
const juce::StringArray& shapeNames();
const juce::StringArray& divisionNames();
const juce::StringArray& sourceNames();
const juce::StringArray& destNames();

// Kesirani pokazivaci: audio nit cita samo atomicne vrijednosti.
class Reader
{
public:
    explicit Reader (juce::AudioProcessorValueTreeState&);
    fa::dsp::EngineParams read() const noexcept;
private:
    std::atomic<float>*modelA,*modelB,*blend,*cutoff,*resonance,*drive,*response,*slope,*input,*output,*mix,*quality,*bypass,
        *routing,*offsetB,*responseB,*lfo2Link;
    struct Lfo { std::atomic<float>*rate,*depth,*glide,*phase,*shape,*sync,*division,*unipolar; } lfos[2];
    struct Slot { std::atomic<float>*source,*dest,*amount,*scale; } slots[fa::dsp::kNumModSlots];
};
}
