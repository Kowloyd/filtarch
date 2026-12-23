#pragma once
#include "PluginProcessor.h"
#include "UI/HardwareLookAndFeel.h"
#include "UI/ResponseDisplay.h"

class FilterArchitectEditor final : public juce::AudioProcessorEditor, private juce::Timer
{
public:
    explicit FilterArchitectEditor (FilterArchitectProcessor&);
    ~FilterArchitectEditor() override;
    void paint (juce::Graphics&) override;
    void resized() override;

private:
    using State = juce::AudioProcessorValueTreeState;
    static constexpr int kW = 1000, kH = 600;

    struct Knob
    {
        juce::Slider slider { juce::Slider::RotaryHorizontalVerticalDrag, juce::Slider::TextBoxBelow };
        juce::Label label;
        std::unique_ptr<State::SliderAttachment> attachment;
    };
    struct Choice
    {
        juce::ComboBox box;
        juce::Label label;
        std::unique_ptr<State::ComboBoxAttachment> attachment;
    };

    void addKnob (Knob&, const char* id, const juce::String& name, const juce::String& tip);
    void addChoice (Choice&, const char* id, const juce::String& name, const juce::String& tip);
    void timerCallback() override;

    FilterArchitectProcessor& proc;
    fa::ui::HardwareLookAndFeel lnf;
    juce::Component content;      // logicka velicina 1000 x 600, skalira se sa prozorom
    fa::ui::ResponseDisplay display;
    Knob cutoff, resonance, drive, response, blend, input, output, mix;
    Choice modelA, modelB, slope, quality;
    juce::Label slopeNote;
    juce::ToggleButton bypass { "Bypass" };
    std::unique_ptr<State::ButtonAttachment> bypassAttachment;
    juce::TooltipWindow tooltips { this, 600 };
    fa::dsp::EngineParams shown;
    double shownRate = 0.0;
};
