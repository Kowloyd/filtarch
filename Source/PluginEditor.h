#pragma once
#include "PluginProcessor.h"
#include "UI/HardwareLookAndFeel.h"
#include "UI/LfoDisplay.h"
#include "UI/ResponseDisplay.h"
#include "UI/SequencerView.h"
#include "UI/SpectrumDisplay.h"
#include "UI/TransferDisplay.h"

class FilterArchitectEditor final : public juce::AudioProcessorEditor, private juce::Timer
{
public:
    explicit FilterArchitectEditor (FilterArchitectProcessor&);
    ~FilterArchitectEditor() override;
    void paint (juce::Graphics&) override;
    void resized() override;
    void mouseDown (const juce::MouseEvent&) override;
    void refresh() { timerCallback(); }
    void useClassic (bool classic) { proc.classicView = classic; applyView(); }
    void openPage (int index) { showPage ((Page) juce::jlimit (0, 4, index)); }

private:
    enum class Page { Modulation, Sequencer, Drive, Spectral, Motion };
    using State = juce::AudioProcessorValueTreeState;
    static constexpr int kW = 1150, kH = 820, kClassicH = 452;

    struct Knob
    {
        juce::Slider slider { juce::Slider::RotaryHorizontalVerticalDrag, juce::Slider::TextBoxBelow };
        juce::Label label;
        std::unique_ptr<State::SliderAttachment> attachment;
        juce::RangedAudioParameter* param = nullptr;
    };
    struct Choice
    {
        juce::ComboBox box;
        juce::Label label;
        std::unique_ptr<State::ComboBoxAttachment> attachment;
    };
    struct Toggle
    {
        juce::ToggleButton button;
        std::unique_ptr<State::ButtonAttachment> attachment;
    };
    struct LfoPanel
    {
        fa::ui::LfoDisplay display;
        Choice shape, division;
        Toggle sync, unipolar;
        Knob rate, depth, glide, phase;
    };
    struct MatrixRow
    {
        Choice source, dest, scale;
        juce::Slider amount { juce::Slider::LinearBar, juce::Slider::TextBoxLeft };
        std::unique_ptr<State::SliderAttachment> attachment;
        float activity = 0.0f;
    };

    void addKnob (Knob&, const juce::String& id, const juce::String& name, const juce::String& tip);
    void addChoice (Choice&, const juce::String& id, const juce::String& name, const juce::String& tip);
    void addToggle (Toggle&, const juce::String& id, const juce::String& name, const juce::String& tip);
    void buildSequencerPage();
    void layoutSequencerPage();
    void showPage (Page);
    void buildDrivePage();
    void layoutDrivePage();
    void buildSpectralPage();
    void layoutSpectralPage();
    void buildMotionPage();
    void layoutMotionPage();
    void buildPresetBar();
    void showPresetMenu();
    void showPresetActions();
    void askPresetName (bool renaming);
    void choosePresetFile (bool exporting);
    void report (const juce::Result&);
    void updatePresetBar (const fa::dsp::EngineParams&);
    void applyView();
    void drawBackground (juce::Graphics&);
    void selectLane (int lane);
    void selectPattern (int index);
    void changePattern (bool mutate);
    void chooseSequenceFile (bool save);
    void showModulation (Knob&, fa::dsp::ModDest, const fa::dsp::EngineParams&);
    void timerCallback() override;

    FilterArchitectProcessor& proc;
    fa::ui::HardwareLookAndFeel lnf;
    juce::Component content;      // logicka velicina 1150 x 820, skalira se sa prozorom
    juce::Component modulationPage, sequencerPage, drivePage, spectralPage, motionPage;
    juce::Component* host = &content;                  // gdje add* funkcije stavljaju kontrole
    fa::ui::ResponseDisplay display;
    Knob cutoff, resonance, drive, response, blend, offsetB, responseB, input, output, mix, keyTrack;
    Choice modelA, modelB, routing, slope, quality;
    LfoPanel lfos[2];
    Toggle lfo2Link, bypass;
    MatrixRow rows[fa::dsp::kNumModSlots];
    juce::TextButton modulationTab { "Modulation" }, sequencerTab { "Sequencer" }, driveTab { "Feedback & Drive" },
                     spectralTab { "Spectral" }, motionTab { "Stereo & Motion" };

    // Stranica sekvencera
    fa::ui::SequencerView steps;
    Toggle laneOn[fa::dsp::kNumSeqLanes], seqRun, seqSync, seqHold, seqKeep;
    juce::TextButton laneEdit[fa::dsp::kNumSeqLanes + 1];
    juce::TextButton patternA { "Pattern A" }, patternB { "Pattern B" }, copyPattern { "Copy to B" },
                     randomize { "Randomize" }, mutate { "Mutate" }, saveSequence { "Save" }, loadSequence { "Load" }, seqReset { "Reset" };
    Knob laneAmount, seqRate, seqSteps, seqLoopStart, seqLoopEnd, seqSwing, seqGate, seqProbability, seqHumanize,
         seqTime, seqMorph, seqEvolve, seqAmount;
    Choice seqDivision, seqDirection, seqTransition;
    std::unique_ptr<juce::FileChooser> chooser;
    Page page = Page::Modulation;

    // Stranica feedbacka i saturacije
    Choice fbMode, satType;
    Knob fbAmount, fbFrequency, fbTone, fbDrive, fbMix, fbStereo, satDrive, satCharacter, satTone, satMix, satOutput;
    fa::ui::TransferDisplay transfer;
    Toggle limiter;
    juce::Label limiterNote;

    // Stranica spektralnog procesora
    fa::ui::SpectrumDisplay spectrum;
    Toggle specOn, specFreeze;
    Choice specSize, specSource;
    Knob specPosition, specFocus, specResonance, specShift, specDeform, specMix;
    juce::Label specNote;

    // Stranica stereo, generativno i Randomize
    Choice stMode;
    Knob stWidth, stMono, lfoStereo[2], genDrift, genRate, genChance, genEvolve, genTime, genLimit, rndIntensity, rndRange;
    Toggle genOn[fa::dsp::kNumGenTargets], rndGroup[fa::presets::kNumRandomGroups];
    juce::TextButton genRestart { "Restart" }, randomAll { "Randomize all" }, randomSelected { "Randomize selected" }, randomUndo { "Undo" };
    juce::Label lockHint;

    // Traka preseta i Classic prikaz
    juce::TextButton presetPrevious { "<" }, presetNext { ">" }, presetName { "Init" }, presetSave { "Save" }, presetMore { "..." }, viewButton { "Classic view" };
    Knob classicRate, classicAmount;
    juce::Label classicNote;
    bool shownClassic = false;
    int presetTick = 0;
    juce::Image background;                   // metal se crta jednom, pa samo kopira

    std::vector<juce::Slider*> knobs;         // za oznaku zakljucavanja
    juce::Label slopeNote;
    juce::TooltipWindow tooltips { this, 600 };
    fa::dsp::EngineParams shown;
    double shownRate = 0.0;
};
