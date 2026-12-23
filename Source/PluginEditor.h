#pragma once
#include "PluginProcessor.h"
#include "UI/HardwareLookAndFeel.h"
#include "UI/LfoDisplay.h"
#include "UI/ResponseDisplay.h"

class FilterArchitectEditor final : public juce::AudioProcessorEditor, private juce::Timer
{
public:
    explicit FilterArchitectEditor (FilterArchitectProcessor&);
    ~FilterArchitectEditor() override;
    void paint (juce::Graphics&) override;
    void resized() override;
    void refresh() { timerCallback(); }

private:
    using State = juce::AudioProcessorValueTreeState;
    static constexpr int kW = 1150, kH = 780;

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
    void showModulation (Knob&, fa::dsp::ModDest, const fa::dsp::EngineParams&);
    void timerCallback() override;

    FilterArchitectProcessor& proc;
    fa::ui::HardwareLookAndFeel lnf;
    juce::Component content;      // logicka velicina 1150 x 780, skalira se sa prozorom
    fa::ui::ResponseDisplay display;
    Knob cutoff, resonance, drive, response, blend, offsetB, responseB, input, output, mix;
    Choice modelA, modelB, routing, slope, quality;
    LfoPanel lfos[2];
    Toggle lfo2Link, bypass;
    MatrixRow rows[fa::dsp::kNumModSlots];
    juce::Label slopeNote;
    juce::TooltipWindow tooltips { this, 600 };
    fa::dsp::EngineParams shown;
    double shownRate = 0.0;
};
