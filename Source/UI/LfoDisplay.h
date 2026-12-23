#pragma once
#include <juce_gui_basics/juce_gui_basics.h>
#include "../DSP/Lfo.h"

namespace fa::ui
{
// Oblik LFO-a preko dva ciklusa, nacrtan istom funkcijom koja pravi modulaciju, i trenutna pozicija.
class LfoDisplay final : public juce::Component
{
public:
    void update (const fa::dsp::LfoParams&, float phase, float value);
    void paint (juce::Graphics&) override;
private:
    fa::dsp::LfoParams params;
    fa::dsp::Lfo shape { 0x51A7u };
    float phase = 0.0f, value = 0.0f;
};
}
