#pragma once
#include <juce_gui_basics/juce_gui_basics.h>

namespace fa::ui
{
namespace colours
{
inline const juce::Colour background { 0xff202224 }, panel { 0xff2a2d30 }, edge { 0xff44494d }, screen { 0xff141617 },
    text { 0xffd9d8d2 }, quiet { 0xff9da19f }, lamp { 0xffe8b84a }, terracotta { 0xffb9583a }, knob { 0xff17191a };
}

class HardwareLookAndFeel final : public juce::LookAndFeel_V4
{
public:
    HardwareLookAndFeel();
    void drawRotarySlider (juce::Graphics&, int, int, int, int, float, float, float, juce::Slider&) override;
    void drawLinearSlider (juce::Graphics&, int, int, int, int, float, float, float, juce::Slider::SliderStyle, juce::Slider&) override;
    void drawToggleButton (juce::Graphics&, juce::ToggleButton&, bool, bool) override;
    void drawComboBox (juce::Graphics&, int, int, bool, int, int, int, int, juce::ComboBox&) override;
    juce::Font getComboBoxFont (juce::ComboBox&) override { return juce::FontOptions (15.0f); }
    juce::Label* createSliderTextBox (juce::Slider&) override;
};
}
