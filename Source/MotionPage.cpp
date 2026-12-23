// Dio FilterArchitectEditor-a: stranica Stereo, Generative i Randomize.
#include "PluginEditor.h"

using namespace juce;
namespace id = fa::params::id;
namespace col = fa::ui::colours;

void FilterArchitectEditor::buildMotionPage()
{
    host = &motionPage;
    addChoice (stMode, id::stMode, "Process", "Mid or Side only: the effect works on that part, and the other passes clean");
    addKnob (stWidth, id::stWidth, "Width", "0 % is mono, 100 % is the original, 200 % doubles the sides");
    addKnob (stMono, id::stMono, "Mono Below", "Keeps bass below this frequency in the centre");
    addKnob (lfoStereo[0], id::lfo (0, "stereo"), "LFO 1 L/R", "Offsets LFO 1 in the right channel. Affects the filter destinations");
    addKnob (lfoStereo[1], id::lfo (1, "stereo"), "LFO 2 L/R", "Offsets LFO 2 in the right channel. Affects the filter destinations");

    addKnob (genDrift, id::genDrift, "Drift", "Slow wandering around the current sound");
    addKnob (genRate, id::genRate, "Drift Rate", "How often Drift picks a new direction");
    addKnob (genChance, id::genChance, "Chance", "Lower values make Drift rest between moves");
    addKnob (genEvolve, id::genEvolve, "Evolve", "Gradually takes the sound further from where it started");
    addKnob (genTime, id::genTime, "Evolve Time", "How long Evolve takes to develop");
    addKnob (genLimit, id::genLimit, "Limit", "The furthest that Drift and Evolve can move anything");
    const auto names = fa::params::genTargetNames();
    for (int i = 0; i < fa::dsp::kNumGenTargets; ++i) addToggle (genOn[i], id::genTarget (i), names[i], "Let Drift and Evolve move this");

    const auto button = [this] (TextButton& b, const String& tip, std::function<void()> action)
    {
        b.setTooltip (tip);
        b.onClick = std::move (action);
        host->addAndMakeVisible (b);
    };
    button (genRestart, "Start Drift and Evolve again from the original sound", [this] { proc.restartGenerative(); });
    button (randomAll, "New values for everything except locked knobs, levels and Mix", [this] { proc.randomize (true, steps.getPattern()); });
    button (randomSelected, "Small changes to the groups below, within Range", [this] { proc.randomize (false, steps.getPattern()); });
    button (randomUndo, "Go back to the sound before the last Randomize. Press again to compare", [this] { proc.undoRandomize(); });
    for (int i = 0; i < fa::presets::kNumRandomGroups; ++i)
        addToggle (rndGroup[i], id::randomGroup (i), fa::params::randomGroupNames()[i], "Include this group in Randomize selected");
    addKnob (rndIntensity, id::rndIntensity, "Intensity", "How far Randomize moves from the current sound");
    addKnob (rndRange, id::rndRange, "Range", "Largest change for Randomize selected");
    lockHint.setText ("Right-click a knob to lock it", dontSendNotification);
    lockHint.setFont (FontOptions (13.0f));
    lockHint.setColour (Label::textColourId, col::quiet);
    host->addAndMakeVisible (lockHint);
}

void FilterArchitectEditor::layoutMotionPage()
{
    const auto knob = [] (Knob& k, int cx, int cy, int d)
    {
        const int w = jmax (84, d);
        k.label.setBounds (cx - 45, cy - d / 2 - 20, 90, 18);
        k.slider.setBounds (cx - w / 2, cy - d / 2, w, d + 20);
    };
    stMode.label.setBounds (30, 516, 190, 18); stMode.box.setBounds (34, 535, 190, 28);
    knob (stWidth, 104, 624, 58);      knob (stMono, 244, 624, 58);
    knob (lfoStereo[0], 104, 736, 58); knob (lfoStereo[1], 244, 736, 58);

    knob (genDrift, 402, 576, 66);  knob (genRate, 492, 576, 58);  knob (genChance, 578, 576, 58);
    knob (genEvolve, 402, 716, 66); knob (genTime, 492, 716, 58);  knob (genLimit, 578, 716, 58);
    for (int i = 0; i < fa::dsp::kNumGenTargets; ++i) genOn[i].button.setBounds (630, 518 + i * 27, 112, 24);
    genRestart.setBounds (632, 752, 100, 28);

    randomAll.setBounds (770, 522, 168, 30);
    randomSelected.setBounds (948, 522, 168, 30);
    lockHint.setBounds (766, 556, 230, 18);
    for (int i = 0; i < fa::presets::kNumRandomGroups; ++i) rndGroup[i].button.setBounds (770 + (i % 3) * 116, 584 + (i / 3) * 30, 114, 24);
    knob (rndIntensity, 826, 716, 66); knob (rndRange, 942, 716, 66);
    randomUndo.setBounds (1006, 752, 110, 28);
}

void FilterArchitectEditor::mouseDown (const MouseEvent& e)
{
    auto* s = dynamic_cast<Slider*> (e.eventComponent);
    if (s == nullptr || ! e.mods.isPopupMenu() || s->getComponentID().isEmpty()) return;
    const auto pid = s->getComponentID();
    const int cc = proc.midiControllerFor (pid);
    PopupMenu m;
    m.setLookAndFeel (&lnf);
    m.addItem (1, "Lock from Randomize", fa::presets::isRandomizable (pid), proc.isLocked (pid));
    if (proc.acceptsMidi())
    {
        m.addSeparator();
        m.addItem (2, proc.learningParameter() == pid ? "Cancel MIDI Learn" : "MIDI Learn");
        if (cc >= 0) m.addItem (3, "Forget MIDI controller " + String (cc));
    }
    m.showMenuAsync (PopupMenu::Options().withTargetComponent (s), [safe = SafePointer<FilterArchitectEditor> (this), pid] (int choice)
    {
        if (safe == nullptr) return;
        auto& p = safe->proc;
        if (choice == 1) p.setLocked (pid, ! p.isLocked (pid));
        if (choice == 2) p.learnMidi (p.learningParameter() == pid ? String() : pid);
        if (choice == 3) p.forgetMidi (pid);
    });
}
