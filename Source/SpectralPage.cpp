// Dio FilterArchitectEditor-a: stranica spektralnog procesora.
#include "PluginEditor.h"

using namespace juce;
namespace id = fa::params::id;
namespace col = fa::ui::colours;

void FilterArchitectEditor::buildSpectralPage()
{
    host = &spectralPage;
    host->addAndMakeVisible (spectrum);
    addToggle (specOn, id::specOn, "On", "Turns spectral processing on. It adds latency, which the host compensates");
    addToggle (specFreeze, id::specFreeze, "Freeze", "Holds the current sound. The other controls keep shaping it");
    addChoice (specSize, id::specSize, "Resolution", "Larger windows separate low tones better and add more latency");
    addChoice (specSource, id::specSource, "Input", "After filter: processes the filtered sound. Parallel: processes the plugin input, and Mix blends it with the filter");
    addKnob (specPosition, id::specPosition, "Position", "Centre for Focus and base pitch for Resonance");
    addKnob (specFocus, id::specFocus, "Focus", "Brings out the area around Position and pushes the rest back");
    addKnob (specResonance, id::specResonance, "Resonance", "Tuned peaks at Position and its harmonics");
    addKnob (specShift, id::specShift, "Shift", "Moves every frequency by the same number of Hz, which breaks harmonic relations");
    addKnob (specDeform, id::specDeform, "Deform", "Moves the tone colour up or down by as much as an octave. Notes stay in place");
    addKnob (specMix, id::specMix, "Mix", "Blend of spectral and filtered sound");
    specResonance.slider.setColour (Slider::rotarySliderFillColourId, col::terracotta);
    specNote.setFont (FontOptions (13.0f));
    specNote.setColour (Label::textColourId, col::quiet);
    host->addAndMakeVisible (specNote);
}

void FilterArchitectEditor::layoutSpectralPage()
{
    const auto choice = [] (Choice& c, int x, int y, int w) { c.label.setBounds (x - 4, y, w, 18); c.box.setBounds (x, y + 19, w, 28); };
    specOn.button.setBounds (108, 491, 50, 24);
    specFreeze.button.setBounds (162, 491, 78, 24);
    choice (specSize, 34, 524, 190);
    choice (specSource, 34, 580, 190);
    specNote.setBounds (30, 632, 200, 18);
    spectrum.setBounds (244, 498, 872, 158);

    int x = 130;
    for (auto* k : { &specPosition, &specFocus, &specResonance, &specShift, &specDeform, &specMix })
    {
        k->label.setBounds (x - 50, 662, 100, 18);
        k->slider.setBounds (x - 42, 684, 84, 88);
        x += 178;
    }
}
