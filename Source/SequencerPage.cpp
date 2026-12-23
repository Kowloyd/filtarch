// Dio FilterArchitectEditor-a: stranica sekvencera.
#include "PluginEditor.h"
#include "DSP/PatternTools.h"

using namespace juce;
namespace id = fa::params::id;
namespace col = fa::ui::colours;

void FilterArchitectEditor::buildSequencerPage()
{
    host = &sequencerPage;
    host->addAndMakeVisible (steps);

    const auto button = [this] (TextButton& b, const String& tip, std::function<void()> action)
    {
        b.setTooltip (tip);
        b.onClick = std::move (action);
        host->addAndMakeVisible (b);
    };

    for (int i = 0; i < fa::dsp::kNumSeqLanes; ++i)
    {
        const auto name = fa::params::laneNames()[i];
        addToggle (laneOn[i], id::seqLane (i, "on"), name, "Turn this lane on or off");
        laneEdit[i].setButtonText ("Edit");
        laneEdit[i].setTitle ("Edit " + name);
        button (laneEdit[i], "Show this lane in the grid", [this, i] { selectLane (i); });
    }
    auto& chance = laneEdit[fa::dsp::kNumSeqLanes];
    chance.setButtonText ("Step probability");
    button (chance, "Show the chance of each step in the grid", [this] { selectLane (fa::ui::SequencerView::kProbabilityView); });

    button (patternA, "Edit pattern A", [this] { selectPattern (0); });
    button (patternB, "Edit pattern B. Pattern Morph moves between the two", [this] { selectPattern (1); });
    button (copyPattern, "Copy the pattern on screen to the other one", [this]
    {
        const int from = steps.getPattern();
        proc.sequences[1 - from].set (proc.sequences[from].get());
    });
    button (randomize, "New musical pattern for the lanes that are on", [this] { changePattern (false); });
    button (mutate, "Small change to a few steps in the lanes that are on", [this] { changePattern (true); });
    button (saveSequence, "Save the pattern on screen to a file", [this] { chooseSequenceFile (true); });
    button (loadSequence, "Load a pattern file into the pattern on screen", [this] { chooseSequenceFile (false); });
    button (seqReset, "Start again from the first step", [this]
    {
        if (auto* reset = proc.state.getParameter (id::seqReset))
        {
            reset->setValueNotifyingHost (1.0f);
            reset->setValueNotifyingHost (0.0f);
        }
    });

    addToggle (seqRun, id::seq ("run"), "Run", "Start or stop the sequencer");
    addToggle (seqSync, id::seq ("sync"), "Sync", "Lock to the host tempo and song position. Stops with the host");
    addToggle (seqHold, id::seq ("hold"), "Hold", "Freeze the current values");
    addToggle (seqKeep, id::seq ("keep"), "Keep", "Skipped steps keep the previous value. When off, they return to zero");

    addChoice (seqDivision, id::seq ("division"), "Step length", "Used when Sync is on. D = dotted, T = triplet");
    addChoice (seqDirection, id::seq ("direction"), "Direction", "Alternate plays from both ends: 1, 16, 2, 15");
    addChoice (seqTransition, id::seq ("transition"), "Transition", "How values move between steps. A step can override this in the grid");

    addKnob (seqRate, id::seq ("rate"), "Rate", "Steps per second. Used when Sync is off");
    addKnob (seqSteps, id::seq ("steps"), "Steps", "Pattern length");
    addKnob (seqLoopStart, id::seq ("loop_start"), "Loop Start", "First step of the loop");
    addKnob (seqLoopEnd, id::seq ("loop_end"), "Loop End", "Last step of the loop, limited by Steps");
    addKnob (seqSwing, id::seq ("swing"), "Swing", "Delays every second step");
    addKnob (seqGate, id::seq ("gate"), "Gate", "Part of the step during which the value is held");
    addKnob (seqProbability, id::seq ("probability"), "Probability", "Scales the chance of every step");
    addKnob (seqHumanize, id::seq ("humanize"), "Humanize", "Small differences in timing and value");
    addKnob (seqTime, id::seq ("time"), "Glide Time", "Length of Glide and Smooth transitions, as part of a step");
    addKnob (seqMorph, id::seq ("morph"), "Pattern Morph", "Moves from pattern A to pattern B");
    addKnob (seqEvolve, id::seq ("evolve"), "Evolve", "Lets the pattern drift slowly. Reset returns to the original");
    addKnob (seqAmount, id::seq ("amount"), "Amount", "Overall amount of the sequencer");
    addKnob (laneAmount, id::seqLane (0, "amount"), "Lane Amount", "Range of the lane shown in the grid");

    selectLane (0);
    selectPattern (0);
}

void FilterArchitectEditor::showPage (Page wanted)
{
    page = wanted;
    background = {};
    modulationPage.setVisible (! shownClassic && page == Page::Modulation);
    sequencerPage.setVisible (! shownClassic && page == Page::Sequencer);
    drivePage.setVisible (! shownClassic && page == Page::Drive);
    spectralPage.setVisible (! shownClassic && page == Page::Spectral);
    motionPage.setVisible (! shownClassic && page == Page::Motion);
    modulationTab.setToggleState (page == Page::Modulation, dontSendNotification);
    sequencerTab.setToggleState (page == Page::Sequencer, dontSendNotification);
    driveTab.setToggleState (page == Page::Drive, dontSendNotification);
    spectralTab.setToggleState (page == Page::Spectral, dontSendNotification);
    motionTab.setToggleState (page == Page::Motion, dontSendNotification);
    repaint();
}

void FilterArchitectEditor::selectLane (int lane)
{
    steps.setLane (lane);
    for (int i = 0; i <= fa::dsp::kNumSeqLanes; ++i) laneEdit[i].setToggleState (i == lane, dontSendNotification);

    // Isto dugme pokazuje kolicinu izabrane trake.
    const bool isLane = lane < fa::dsp::kNumSeqLanes;
    laneAmount.slider.setVisible (isLane);
    laneAmount.label.setVisible (isLane);
    if (! isLane) return;
    const auto pid = id::seqLane (lane, "amount");
    laneAmount.attachment.reset();
    laneAmount.attachment = std::make_unique<State::SliderAttachment> (proc.state, pid, laneAmount.slider);
    laneAmount.param = proc.state.getParameter (pid);
    laneAmount.slider.setComponentID (pid);
}

void FilterArchitectEditor::selectPattern (int index)
{
    steps.setPattern (index);
    patternA.setToggleState (index == 0, dontSendNotification);
    patternB.setToggleState (index == 1, dontSendNotification);
    copyPattern.setButtonText (index == 0 ? "Copy to B" : "Copy to A");
}

void FilterArchitectEditor::changePattern (bool onlyMutate)
{
    const auto p = proc.reader.read();
    const auto seed = (std::uint32_t) Random::getSystemRandom().nextInt();
    auto& store = proc.sequences[steps.getPattern()];
    store.set (onlyMutate ? fa::dsp::mutatePattern (store.get(), p.seq.laneOn, p.seq.steps, seed)
                          : fa::dsp::randomizePattern (store.get(), p.seq.laneOn, seed));
    steps.repaint();
}

void FilterArchitectEditor::chooseSequenceFile (bool save)
{
    const auto folder = File::getSpecialLocation (File::userDocumentsDirectory);
    chooser = std::make_unique<FileChooser> (save ? "Save pattern" : "Load pattern",
                                             save ? folder.getChildFile ("Pattern.faseq") : folder, "*.faseq");
    const int mode = save ? FileBrowserComponent::saveMode | FileBrowserComponent::canSelectFiles | FileBrowserComponent::warnAboutOverwriting
                           : FileBrowserComponent::openMode | FileBrowserComponent::canSelectFiles;

    chooser->launchAsync (mode, [this, save, target = steps.getPattern()] (const FileChooser& c)
    {
        const auto file = c.getResult();
        if (file == File()) return;      // korisnik je odustao

        bool ok = false;
        if (save) ok = fa::presets::savePattern (file.withFileExtension ("faseq"), proc.sequences[target].get());
        else
        {
            fa::dsp::SequenceData data;
            ok = fa::presets::loadPattern (file, data);
            if (ok) proc.sequences[target].set (data);
        }
        steps.repaint();
        if (! ok)
            AlertWindow::showMessageBoxAsync (MessageBoxIconType::WarningIcon, save ? "Pattern not saved" : "Pattern not loaded",
                                              save ? "The file could not be written. Try another folder."
                                                   : "This is not a Filter Architect pattern file.");
    });
}

void FilterArchitectEditor::layoutSequencerPage()
{
    for (int i = 0; i < fa::dsp::kNumSeqLanes; ++i)
    {
        laneOn[i].button.setBounds (32, 496 + i * 25, 112, 24);
        laneEdit[i].setBounds (146, 496 + i * 25, 48, 24);
    }
    laneEdit[fa::dsp::kNumSeqLanes].setBounds (32, 676, 162, 26);

    const auto knob = [] (Knob& k, int cx, int cy, int d)
    {
        const int w = jmax (84, d);
        k.label.setBounds (cx - 48, cy - d / 2 - 20, 96, 18);
        k.slider.setBounds (cx - w / 2, cy - d / 2, w, d + 20);
    };
    knob (laneAmount, 113, 750, 44);

    steps.setBounds (206, 496, 560, 208);
    int x = 206;
    for (auto* b : { &patternA, &patternB, &copyPattern, &randomize, &mutate, &saveSequence, &loadSequence })
    {
        b->setBounds (x, 712, 76, 26);
        x += 80;
    }
    x = 206;
    for (auto* c : { &seqDivision, &seqDirection, &seqTransition })
    {
        c->label.setBounds (x - 4, 743, 180, 18);
        c->box.setBounds (x, 762, 180, 28);
        x += 190;
    }

    x = 782;
    for (auto* t : { &seqRun, &seqSync, &seqHold, &seqKeep }) { t->button.setBounds (x, 496, 66, 24); x += 68; }
    seqReset.setBounds (1056, 495, 62, 26);

    Knob* const grid[3][4] { { &seqRate, &seqSteps, &seqLoopStart, &seqLoopEnd },
                             { &seqSwing, &seqGate, &seqProbability, &seqHumanize },
                             { &seqTime, &seqMorph, &seqEvolve, &seqAmount } };
    for (int row = 0; row < 3; ++row)
        for (int column = 0; column < 4; ++column)
            knob (*grid[row][column], 822 + column * 85, 572 + row * 88, 44);
}
