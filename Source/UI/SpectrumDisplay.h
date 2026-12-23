#pragma once
#include <juce_gui_basics/juce_gui_basics.h>
#include "../DSP/SpectralProcessor.h"

namespace fa::ui
{
// Spektar iza spektralne obrade, uzivo, sa oznakom Position. Audio nit samo upisuje nivoe opsega.
class SpectrumDisplay final : public juce::Component
{
public:
    void update (const fa::dsp::SpectrumTelemetry&, bool active, bool frozen, float positionHz);
    void paint (juce::Graphics&) override;
private:
    static constexpr int kBands = fa::dsp::SpectrumTelemetry::kBands;
    static constexpr float kFloor = -96.0f;
    std::array<float, kBands> shown = [] { std::array<float, kBands> a {}; a.fill (kFloor); return a; }();
    bool on = false, freeze = false;
    float position = 1000.0f;
};
}
