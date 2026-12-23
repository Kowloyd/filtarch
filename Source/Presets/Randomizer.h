#pragma once
// Randomize na zahtjev korisnika. Radi na niti interfejsa, kroz iste parametre kao i DAW.
#include "../Parameters/Parameters.h"
#include "../DSP/PatternTools.h"

namespace fa::presets
{
enum class RandomGroup { Filter, Modulation, Sequencer, Feedback, Saturation, Spectral };
constexpr int kNumRandomGroups = 6;

struct RandomizeOptions
{
    bool everything = true;                     // false: samo izabrane grupe, u opsegu oko trenutne vrijednosti
    float intensity = 1.0f;                     // 0..1, koliko daleko od trenutne vrijednosti
    float range = 0.25f;                        // samo za izabrane grupe: najveci pomak, 1 = cijeli hod dugmeta
    std::array<bool, kNumRandomGroups> groups {};
    juce::StringArray locked;                   // ID-ovi koji se nikad ne mijenjaju
};

// Nivoi, Mix, limiter, bypass, oversampling, Run i ukljucenje FFT-a se nikad ne diraju.
void randomize (juce::AudioProcessorValueTreeState&, fa::dsp::SequenceStore& pattern, const RandomizeOptions&, juce::Random&);
bool isRandomizable (const juce::String& parameterID);
}
