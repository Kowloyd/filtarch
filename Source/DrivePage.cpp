// Dio FilterArchitectEditor-a: stranica feedbacka i saturacije.
#include "PluginEditor.h"

using namespace juce;
namespace id = fa::params::id;
namespace col = fa::ui::colours;

void FilterArchitectEditor::buildDrivePage()
{
    host = &drivePage;
    addChoice (fbMode, id::fbMode, "Position", "Around filter: the loop runs through the filter and saturation. After filter: a tuned resonator");
    addKnob (fbAmount, id::fbAmount, "Amount", "Near 100 % the loop sings by itself. Negative sounds hollow and an octave lower");
    addKnob (fbFrequency, id::fbFrequency, "Frequency", "Pitch of the loop. The filter shifts it when the loop runs around the filter");
    addKnob (fbTone, id::fbTone, "Tone", "Lower values lose highs faster on every pass");
    addKnob (fbDrive, id::fbDrive, "Drive", "Distortion inside the loop. Also makes it sing sooner");
    addKnob (fbMix, id::fbMix, "Mix", "Level of the resonator. Used after the filter only");
    addKnob (fbStereo, id::fbStereo, "Stereo", "Tunes left and right apart, up to one semitone each way");
    fbAmount.slider.setColour (Slider::rotarySliderFillColourId, col::terracotta);

    host->addAndMakeVisible (transfer);
    addChoice (satType, id::satType, "Type", "Final distortion after the filter");
    addKnob (satDrive, id::satDrive, "Drive", "Level into the distortion");
    addKnob (satCharacter, id::satCharacter, "Character", "Adds even harmonics. With Fold, adds more folds");
    addKnob (satTone, id::satTone, "Tone", "Tilts from dark to bright around 800 Hz");
    addKnob (satMix, id::satMix, "Mix", "Blend with the clean signal");
    addKnob (satOutput, id::satOutput, "Output", "Level after the distortion");
}

void FilterArchitectEditor::layoutDrivePage()
{
    const auto knob = [] (Knob& k, int cx, int cy, int d)
    {
        const int w = jmax (84, d);
        k.label.setBounds (cx - 50, cy - d / 2 - 21, 100, 18);
        k.slider.setBounds (cx - w / 2, cy - d / 2, w, d + 20);
    };
    const auto choice = [] (Choice& c, int x, int y, int w) { c.label.setBounds (x - 4, y, w, 18); c.box.setBounds (x, y + 19, w, 28); };

    choice (fbMode, 34, 524, 190);
    knob (fbAmount, 320, 578, 96); knob (fbFrequency, 460, 578, 96);
    knob (fbTone, 86, 718, 66); knob (fbDrive, 214, 718, 66); knob (fbMix, 342, 718, 66); knob (fbStereo, 470, 718, 66);

    choice (satType, 566, 524, 190);
    transfer.setBounds (776, 500, 340, 148);
    int x = 616;
    for (auto* k : { &satDrive, &satCharacter, &satTone, &satMix, &satOutput }) { knob (*k, x, 718, 66); x += 112; }
}
