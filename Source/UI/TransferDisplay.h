#pragma once
#include <juce_gui_basics/juce_gui_basics.h>
#include "../DSP/SaturationEngine.h"

namespace fa::ui
{
// Prenosna kriva saturacije (ulaz lijevo-desno, izlaz dolje-gore), racunata istom funkcijom kao zvuk.
class TransferDisplay final : public juce::Component
{
public:
    void update (const fa::dsp::SaturationParams&, float driveMod, float characterMod);
    void paint (juce::Graphics&) override;
private:
    fa::dsp::SaturationType type = fa::dsp::SaturationType::Off;
    float driveDb = 0.0f, character = 0.0f, mix = 1.0f;
};
}
