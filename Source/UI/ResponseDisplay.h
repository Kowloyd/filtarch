#pragma once
#include <juce_dsp/juce_dsp.h>
#include <juce_gui_basics/juce_gui_basics.h>
#include "../DSP/FilterEngine.h"

namespace fa::ui
{
// Crta stvarni odziv: propusta tihi impuls kroz isti DSP kod koji obradjuje zvuk.
class ResponseDisplay final : public juce::Component
{
public:
    ResponseDisplay();
    void update (const fa::dsp::EngineParams&, double sampleRate);
    void setLiveCutoff (float hz);      // 0 = nema modulacije
    void paint (juce::Graphics&) override;
private:
    static constexpr int kOrder = 14, kSize = 1 << kOrder;
    juce::dsp::FFT fft { kOrder };
    std::vector<float> data;
    std::vector<float> curve;      // dB, logaritamski raspored
    float cutoff = 1000.0f, live = 0.0f;
    static constexpr float kMinDb = -60.0f, kMaxDb = 30.0f;
};
}
