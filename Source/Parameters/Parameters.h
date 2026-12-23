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
    mix = "mix", quality = "quality", bypass = "bypass";
}

juce::AudioProcessorValueTreeState::ParameterLayout createLayout();
const juce::StringArray& modelNames();

// Kesirani pokazivaci: audio nit cita samo atomicne vrijednosti.
class Reader
{
public:
    explicit Reader (juce::AudioProcessorValueTreeState&);
    fa::dsp::EngineParams read() const noexcept;
private:
    std::atomic<float>*modelA,*modelB,*blend,*cutoff,*resonance,*drive,*response,*slope,*input,*output,*mix,*quality,*bypass;
};
}
