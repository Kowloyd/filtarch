#include "PluginEditor.h"
#include <tuple>

using namespace juce;
namespace id = fa::params::id;
namespace col = fa::ui::colours;

FilterArchitectEditor::FilterArchitectEditor (FilterArchitectProcessor& p) : AudioProcessorEditor (p), proc (p)
{
    setLookAndFeel (&lnf);
    addAndMakeVisible (content);
    content.setInterceptsMouseClicks (false, true);
    content.addAndMakeVisible (display);

    addChoice (modelA, id::modelA, "Model A", "Main filter circuit");
    addChoice (modelB, id::modelB, "Model B", "Second circuit, heard as Model Morph is raised");
    addChoice (slope, id::slope, "Slope", "Steepness. Each model uses only the slopes its circuit allows");
    addChoice (quality, id::quality, "Oversampling", "Higher values reduce aliasing and use more CPU");
    addKnob (cutoff, id::cutoff, "Cutoff", "Filter frequency");
    addKnob (resonance, id::resonance, "Resonance", "Emphasis at the cutoff. Most analog models self-oscillate near 100 %");
    addKnob (drive, id::drive, "Drive", "Level into the circuit. Clean Digital is linear and ignores it");
    addKnob (response, id::response, "Response", "Continuous sweep: LP, Notch, HP, BP");
    addKnob (blend, id::blend, "Model Morph", "Moves from Model A to Model B");
    addKnob (input, id::input, "Input", "Input gain");
    addKnob (output, id::output, "Output", "Output gain");
    addKnob (mix, id::mix, "Mix", "Dry and filtered balance");
    resonance.slider.setColour (Slider::rotarySliderFillColourId, col::terracotta);

    slopeNote.setFont (FontOptions (14.0f));
    slopeNote.setColour (Label::textColourId, col::quiet);
    content.addAndMakeVisible (slopeNote);
    content.addAndMakeVisible (bypass);
    bypassAttachment = std::make_unique<State::ButtonAttachment> (proc.state, id::bypass, bypass);

    sendLookAndFeelChange();   // kontrole su nastale prije nego sto su dobile izgled

    setResizable (true, true);
    setResizeLimits (700, 420, 2000, 1200);
    getConstrainer()->setFixedAspectRatio ((double) kW / kH);
    setSize (kW, kH);
    timerCallback();
    startTimerHz (30);
}

FilterArchitectEditor::~FilterArchitectEditor() { setLookAndFeel (nullptr); }

void FilterArchitectEditor::addKnob (Knob& k, const char* pid, const String& name, const String& tip)
{
    k.slider.setTextBoxStyle (Slider::TextBoxBelow, false, 100, 20);
    k.slider.setTooltip (tip);
    k.slider.setTitle (name);
    k.label.setText (name, dontSendNotification);
    k.label.setJustificationType (Justification::centred);
    k.label.setFont (FontOptions (15.0f));
    content.addAndMakeVisible (k.slider);
    content.addAndMakeVisible (k.label);
    k.attachment = std::make_unique<State::SliderAttachment> (proc.state, pid, k.slider);
    if (auto* par = proc.state.getParameter (pid))
        k.slider.setDoubleClickReturnValue (true, par->convertFrom0to1 (par->getDefaultValue()));
}

void FilterArchitectEditor::addChoice (Choice& c, const char* pid, const String& name, const String& tip)
{
    if (auto* par = dynamic_cast<AudioParameterChoice*> (proc.state.getParameter (pid))) c.box.addItemList (par->choices, 1);
    c.box.setTooltip (tip);
    c.box.setTitle (name);
    c.label.setText (name, dontSendNotification);
    c.label.setFont (FontOptions (14.0f));
    c.label.setColour (Label::textColourId, col::quiet);
    content.addAndMakeVisible (c.box);
    content.addAndMakeVisible (c.label);
    c.attachment = std::make_unique<State::ComboBoxAttachment> (proc.state, pid, c.box);
}

void FilterArchitectEditor::timerCallback()
{
    const auto p = proc.reader.read();
    const double sr = proc.getSampleRate() > 0 ? proc.getSampleRate() : 48000.0;
    const auto key = [] (const fa::dsp::EngineParams& e) { return std::tuple (e.modelA, e.modelB, e.blend, e.cutoffHz, e.resonance, e.response, e.slope, e.mix, e.oversamplingStages); };
    if (juce::exactlyEqual (shownRate, sr) && key (p) == key (shown)) return;
    shown = p; shownRate = sr;
    display.update (p, sr);

    static const char* names[] { "12", "18", "24", "36" };
    const auto eff = fa::dsp::effectiveSlope (p.modelA, p.slope);
    const bool hp6 = p.modelA == fa::dsp::FilterModel::KorgMs20 && p.response > 1.5 && p.response < 2.5;
    slopeNote.setText ("Active slope: " + String (hp6 ? "6" : names[(int) eff]) + " dB/oct", dontSendNotification);
}

void FilterArchitectEditor::paint (Graphics& g)
{
    g.fillAll (col::background);
    g.addTransform (AffineTransform::scale ((float) getWidth() / kW));
    const auto panel = [&g] (int x, int y, int w, int h)
    {
        const auto r = Rectangle<int> (x, y, w, h).toFloat();
        g.setColour (col::panel); g.fillRoundedRectangle (r, 5.0f);
        g.setColour (col::edge);  g.drawRoundedRectangle (r.reduced (0.5f), 5.0f, 1.0f);
    };
    panel (20, 64, 250, 516); panel (286, 64, 694, 250); panel (286, 330, 694, 250);
    g.setColour (col::text);
    g.setFont (FontOptions (24.0f, Font::bold));
    g.drawText ("Filter Architect", 22, 16, 400, 34, Justification::centredLeft);
}

void FilterArchitectEditor::resized()
{
    content.setTransform (AffineTransform::scale ((float) getWidth() / kW));
    content.setBounds (0, 0, kW, kH);
    bypass.setBounds (884, 20, 96, 26);

    const auto choice = [] (Choice& c, int y) { c.label.setBounds (36, y, 218, 20); c.box.setBounds (40, y + 22, 210, 30); };
    choice (modelA, 78); choice (modelB, 142); choice (slope, 206);
    slopeNote.setBounds (36, 260, 218, 20);
    choice (quality, 286);
    const auto knob = [] (Knob& k, int cx, int cy, int d)   // cx, cy = centar dugmeta
    {
        const int w = jmax (96, d);
        k.label.setBounds (cx - 50, cy - d / 2 - 24, 100, 20);
        k.slider.setBounds (cx - w / 2, cy - d / 2, w, d + 22);
    };
    knob (input, 90, 500, 84); knob (output, 200, 500, 84);
    display.setBounds (298, 76, 670, 226);
    knob (cutoff, 376, 452, 160);
    knob (resonance, 516, 452, 106);
    knob (drive, 628, 452, 106);
    knob (response, 734, 452, 84);
    knob (blend, 832, 452, 84);
    knob (mix, 928, 452, 84);
}
