#include "PluginEditor.h"
#include <tuple>

using namespace juce;
using fa::dsp::ModDest;
namespace id = fa::params::id;
namespace col = fa::ui::colours;

namespace
{
const Rectangle<int> kSetup { 20, 60, 226, 372 }, kFilter { 258, 60, 872, 372 },
                     kLfo[2] { { 20, 484, 276, 316 }, { 308, 484, 276, 316 } }, kMatrix { 596, 484, 534, 316 },
                     kSequencer { 20, 484, 1110, 316 }, kFeedback { 20, 484, 520, 316 }, kSaturation { 552, 484, 578, 316 },
                     kStereo { 20, 484, 316, 316 }, kGenerative { 348, 484, 396, 316 }, kRandom { 756, 484, 374, 316 };
constexpr int kRowY = 542, kRowH = 31;
}

FilterArchitectEditor::FilterArchitectEditor (FilterArchitectProcessor& p) : AudioProcessorEditor (p), proc (p), steps (p.sequences)
{
    setLookAndFeel (&lnf);
    addAndMakeVisible (content);
    content.setInterceptsMouseClicks (false, true);
    content.addAndMakeVisible (display);

    addChoice (modelA, id::modelA, "Model A", "Main filter circuit");
    addChoice (modelB, id::modelB, "Model B", "Second circuit. Raise A/B Morph to hear it");
    addChoice (routing, id::routing, "Routing", "Parallel: Morph fades from A to B. Serial: A feeds B, and Morph sets how much of B is heard");
    addChoice (slope, id::slope, "Slope", "Steepness. Each model uses only the slopes its circuit allows");
    addChoice (quality, id::quality, "Oversampling", "Higher values reduce aliasing and use more CPU");
    addKnob (cutoff, id::cutoff, "Cutoff", "Filter frequency");
    addKnob (resonance, id::resonance, "Resonance", "Emphasis at the cutoff. Most analog models self-oscillate near 100 %");
    addKnob (drive, id::drive, "Drive", "Level into the circuit. Clean Digital is linear and ignores it");
    addKnob (response, id::response, "Response", "Filter A: continuous sweep through LP, Notch, HP, BP");
    addKnob (blend, id::blend, "A/B Morph", "0 % is Model A only");
    addKnob (offsetB, id::offsetB, "B Offset", "Cutoff of filter B relative to A, in semitones");
    addKnob (responseB, id::responseB, "B Response", "Filter B: continuous sweep through LP, Notch, HP, BP");
    addKnob (input, id::input, "Input", "Input gain");
    addKnob (output, id::output, "Output", "Output gain");
    addKnob (mix, id::mix, "Mix", "Dry and filtered balance");
    addKnob (keyTrack, id::keyTrack, "Key Track", "Cutoff follows incoming MIDI notes. 100 % is exact, C4 is neutral");
    resonance.slider.setColour (Slider::rotarySliderFillColourId, col::terracotta);

    for (auto* pg : { &modulationPage, &sequencerPage, &drivePage, &spectralPage, &motionPage })
    {
        content.addChildComponent (pg);
        pg->setInterceptsMouseClicks (false, true);
    }
    for (auto* tab : { &modulationTab, &sequencerTab, &driveTab, &spectralTab, &motionTab }) content.addAndMakeVisible (tab);
    modulationTab.onClick = [this] { showPage (Page::Modulation); };
    sequencerTab.onClick  = [this] { showPage (Page::Sequencer); };
    driveTab.onClick      = [this] { showPage (Page::Drive); };
    spectralTab.onClick   = [this] { showPage (Page::Spectral); };
    motionTab.onClick     = [this] { showPage (Page::Motion); };

    host = &modulationPage;
    for (int i = 0; i < 2; ++i)
    {
        auto& l = lfos[i];
        host->addAndMakeVisible (l.display);
        addChoice (l.shape, id::lfo (i, "shape"), "Shape", "Waveform");
        addChoice (l.division, id::lfo (i, "division"), "Division", "Cycle length when Sync is on. D = dotted, T = triplet");
        addToggle (l.sync, id::lfo (i, "sync"), "Sync", "Lock to the host tempo and song position");
        addToggle (l.unipolar, id::lfo (i, "unipolar"), "Unipolar", "Moves only upward from the set value");
        addKnob (l.rate, id::lfo (i, "rate"), "Rate", "0.01 Hz to 2 kHz. Used when Sync is off");
        addKnob (l.depth, id::lfo (i, "depth"), "Depth", "Overall amount of this LFO");
        addKnob (l.glide, id::lfo (i, "glide"), "Glide", "Turns jumps into curves. Sine and Complex have no jumps to smooth");
        addKnob (l.phase, id::lfo (i, "phase"), "Phase", "Start position in the cycle");
    }
    addToggle (lfo2Link, id::lfo2Link, "Link to 1", "LFO 2 follows the timing of LFO 1 and keeps its own shape, phase and depth");

    for (int i = 0; i < fa::dsp::kNumModSlots; ++i)
    {
        auto& r = rows[i];
        const String n = "Slot " + String (i + 1) + " ";
        addChoice (r.source, id::mod (i, "source"), n + "source", "Modulation source");
        addChoice (r.dest, id::mod (i, "dest"), n + "destination", "What this slot moves");
        addChoice (r.scale, id::mod (i, "scale"), n + "scale", "Optional: a second source that fades this slot in and out");
        for (auto* c : { &r.source, &r.dest, &r.scale }) c->label.setVisible (false);
        r.amount.setTitle (n + "amount");
        r.amount.setTooltip ("Amount and direction. Double-click for zero");
        r.amount.setColour (Slider::textBoxTextColourId, col::text);
        host->addAndMakeVisible (r.amount);
        r.attachment = std::make_unique<State::SliderAttachment> (proc.state, id::mod (i, "amount"), r.amount);
        r.amount.setDoubleClickReturnValue (true, 0.0);
    }

    buildSequencerPage();
    buildDrivePage();
    buildSpectralPage();
    buildMotionPage();
    host = &content;

    slopeNote.setFont (FontOptions (13.0f));
    slopeNote.setColour (Label::textColourId, col::quiet);
    content.addAndMakeVisible (slopeNote);
    addToggle (bypass, id::bypass, "Bypass", "Pass the input through unchanged");
    addToggle (limiter, id::limiter, "Limiter", "Keeps the output below 0 dBFS. Does nothing to quieter sound");
    limiterNote.setFont (FontOptions (14.0f));
    limiterNote.setColour (Label::textColourId, col::terracotta.brighter (0.4f));
    limiterNote.setJustificationType (Justification::centredRight);
    content.addAndMakeVisible (limiterNote);

    buildPresetBar();
    showPage (Page::Modulation);
    sendLookAndFeelChange();   // kontrole su nastale prije nego sto su dobile izgled

    setResizable (true, true);
    setResizeLimits (862, 615, 2300, 1640);
    getConstrainer()->setFixedAspectRatio ((double) kW / kH);
    setSize (kW, kH);
    applyView();
    timerCallback();
    startTimerHz (30);
}

FilterArchitectEditor::~FilterArchitectEditor() { setLookAndFeel (nullptr); }

void FilterArchitectEditor::addKnob (Knob& k, const String& pid, const String& name, const String& tip)
{
    k.slider.setTextBoxStyle (Slider::TextBoxBelow, false, 84, 20);
    k.slider.setTooltip (tip);
    k.slider.setTitle (name);
    k.slider.setComponentID (pid);
    k.slider.addMouseListener (this, false);
    knobs.push_back (&k.slider);
    k.label.setText (name, dontSendNotification);
    k.label.setJustificationType (Justification::centred);
    k.label.setFont (FontOptions (14.0f));
    host->addAndMakeVisible (k.slider);
    host->addAndMakeVisible (k.label);
    k.attachment = std::make_unique<State::SliderAttachment> (proc.state, pid, k.slider);
    k.param = proc.state.getParameter (pid);
    k.slider.setDoubleClickReturnValue (true, k.param->convertFrom0to1 (k.param->getDefaultValue()));
}

void FilterArchitectEditor::addChoice (Choice& c, const String& pid, const String& name, const String& tip)
{
    if (auto* par = dynamic_cast<AudioParameterChoice*> (proc.state.getParameter (pid))) c.box.addItemList (par->choices, 1);
    c.box.setTooltip (tip);
    c.box.setTitle (name);
    c.label.setText (name, dontSendNotification);
    c.label.setFont (FontOptions (14.0f));
    c.label.setColour (Label::textColourId, col::quiet);
    host->addAndMakeVisible (c.box);
    host->addAndMakeVisible (c.label);
    c.attachment = std::make_unique<State::ComboBoxAttachment> (proc.state, pid, c.box);
}

void FilterArchitectEditor::addToggle (Toggle& t, const String& pid, const String& name, const String& tip)
{
    t.button.setButtonText (name);
    t.button.setTooltip (tip);
    host->addAndMakeVisible (t.button);
    t.attachment = std::make_unique<State::ButtonAttachment> (proc.state, pid, t.button);
}

// Pokazuje na dugmetu gdje se parametar trenutno nalazi pod modulacijom.
void FilterArchitectEditor::showModulation (Knob& k, ModDest d, const fa::dsp::EngineParams& p)
{
    bool routed = false;
    for (const auto& s : p.mod.slots)
        routed = routed || (s.dest == d && s.source != fa::dsp::ModSource::None && std::abs (s.amount) > 0.0);
    static constexpr ModDest laneTargets[] { ModDest::Cutoff, ModDest::Resonance, ModDest::Drive, ModDest::Response, ModDest::Morph };
    routed = routed || (d == ModDest::FbAmount && p.seq.run && p.seq.laneOn[(size_t) fa::dsp::SeqLane::Feedback]);
    for (size_t l = 0; l < std::size (laneTargets); ++l)
        routed = routed || (p.seq.run && p.seq.laneOn[l] && laneTargets[l] == d);
    if (p.generative.drift > 0.0 || p.generative.evolve > 0.0)
        for (int i = 0; i < fa::dsp::kNumGenTargets; ++i)
            routed = routed || (fa::dsp::kGenTargets[i] == d && p.generative.on[(size_t) i]);

    auto& props = k.slider.getProperties();
    if (! routed)
    {
        if (props.contains ("mod")) { props.remove ("mod"); k.slider.repaint(); }
        return;
    }
    const float m = proc.telemetry().dest[(int) d].load (std::memory_order_relaxed);
    const float base = k.param->convertFrom0to1 (k.param->getValue());
    const bool octaves = d == ModDest::Cutoff || d == ModDest::Lfo1Rate || d == ModDest::Lfo2Rate || d == ModDest::FbFrequency || d == ModDest::SpecPosition;
    const auto range = k.param->getNormalisableRange();
    const float v = jlimit (range.start, range.end, octaves ? base * std::exp2 (m) : base + m);
    const float n = k.param->convertTo0to1 (v);
    if (! props.contains ("mod") || std::abs ((float) props["mod"] - n) > 0.002f) { props.set ("mod", n); k.slider.repaint(); }
}

void FilterArchitectEditor::timerCallback()
{
    const auto p = proc.reader.read();
    const auto& t = proc.telemetry();
    updatePresetBar (p);

    for (int i = 0; i < 2; ++i)
    {
        auto& l = lfos[i];
        l.display.update (p.mod.lfo[i], t.lfoPhase[i].load (std::memory_order_relaxed), t.lfo[i].load (std::memory_order_relaxed));
        const bool linked = i == 1 && p.mod.lfo2Linked, sync = p.mod.lfo[i].sync;
        l.rate.slider.setEnabled (! linked && ! sync); l.rate.slider.setAlpha (linked || sync ? 0.4f : 1.0f);
        l.division.box.setEnabled (! linked && sync);  l.division.box.setAlpha (linked || ! sync ? 0.4f : 1.0f);
        l.sync.button.setEnabled (! linked);           l.sync.button.setAlpha (linked ? 0.4f : 1.0f);
    }
    showModulation (cutoff, ModDest::Cutoff, p);       showModulation (resonance, ModDest::Resonance, p);
    showModulation (drive, ModDest::Drive, p);         showModulation (response, ModDest::Response, p);
    showModulation (blend, ModDest::Morph, p);         showModulation (offsetB, ModDest::OffsetB, p);
    showModulation (responseB, ModDest::ResponseB, p); showModulation (mix, ModDest::Mix, p);
    showModulation (output, ModDest::Output, p);
    showModulation (lfos[0].rate, ModDest::Lfo1Rate, p);   showModulation (lfos[1].rate, ModDest::Lfo2Rate, p);
    showModulation (lfos[0].depth, ModDest::Lfo1Depth, p); showModulation (lfos[1].depth, ModDest::Lfo2Depth, p);
    showModulation (seqAmount, ModDest::SeqAmount, p);
    showModulation (fbAmount, ModDest::FbAmount, p);   showModulation (fbFrequency, ModDest::FbFrequency, p);
    showModulation (satDrive, ModDest::SatDrive, p);   showModulation (satCharacter, ModDest::SatCharacter, p);

    showModulation (specPosition, ModDest::SpecPosition, p);   showModulation (specShift, ModDest::SpecShift, p);
    showModulation (specDeform, ModDest::SpecDeform, p);       showModulation (specResonance, ModDest::SpecResonance, p);
    showModulation (specMix, ModDest::SpecMix, p);             showModulation (stWidth, ModDest::StereoWidth, p);
    randomUndo.setEnabled (proc.canUndoRandomize());
    for (auto* s : knobs)
    {
        const bool now = proc.isLocked (s->getComponentID());
        const bool learn = proc.learningParameter() == s->getComponentID();
        if (learn != s->getProperties().contains ("learn"))
        {
            if (learn) s->getProperties().set ("learn", true); else s->getProperties().remove ("learn");
            s->repaint();
        }
        if (now == s->getProperties().contains ("locked")) continue;
        if (now) s->getProperties().set ("locked", true); else s->getProperties().remove ("locked");
        s->repaint();
    }
    if (page == Page::Spectral)
    {
        spectrum.update (proc.spectrum(), p.spectral.on, p.spectral.on && p.spectral.freeze,
                         (float) p.spectral.positionHz * std::exp2 (t.dest[(int) ModDest::SpecPosition].load (std::memory_order_relaxed)));
        const double rate = proc.getSampleRate() > 0 ? proc.getSampleRate() : 48000.0;
        specNote.setText (p.spectral.on ? "Total latency: " + String (1000.0 * proc.getLatencySamples() / rate, 1) + " ms" : String(), dontSendNotification);
    }

    const bool after = p.feedback.mode == fa::dsp::FeedbackMode::AfterFilter;
    fbMix.slider.setEnabled (after); fbMix.slider.setAlpha (after ? 1.0f : 0.4f);
    transfer.update (p.saturation, t.dest[(int) ModDest::SatDrive].load (std::memory_order_relaxed), t.dest[(int) ModDest::SatCharacter].load (std::memory_order_relaxed));
    const float reduction = -Decibels::gainToDecibels (t.limiterGain.load (std::memory_order_relaxed));
    limiterNote.setText (reduction > 0.1f ? "-" + String (reduction, 1) + " dB" : String(), dontSendNotification);
    display.setLiveCutoff (cutoff.slider.getProperties().contains ("mod")
                               ? cutoff.param->convertFrom0to1 ((float) cutoff.slider.getProperties()["mod"]) : 0.0f);

    steps.setPlayback (t.step.load (std::memory_order_relaxed), p.seq.steps, p.seq.loopStart, p.seq.loopEnd);
    seqRate.slider.setEnabled (! p.seq.sync);    seqRate.slider.setAlpha (p.seq.sync ? 0.4f : 1.0f);
    seqDivision.box.setEnabled (p.seq.sync);     seqDivision.box.setAlpha (p.seq.sync ? 1.0f : 0.4f);

    for (int i = 0; i < fa::dsp::kNumModSlots; ++i)
    {
        const auto& s = p.mod.slots[(size_t) i];
        const bool on = s.source != fa::dsp::ModSource::None && s.dest != ModDest::None;
        const float v = on && std::abs (s.amount) > 0.0 ? 0.25f + 0.75f * std::abs (t.lfo[(int) s.source - 1].load (std::memory_order_relaxed)) : 0.0f;
        if (page == Page::Modulation && std::abs (v - rows[i].activity) > 0.02f)
        {
            rows[i].activity = v;
            const float k = (float) getWidth() / kW;
            repaint (Rectangle<float> (717 * k, (float) (kRowY + i * kRowH) * k, 26 * k, 28 * k).toNearestInt());
        }
    }

    const double sr = proc.getSampleRate() > 0 ? proc.getSampleRate() : 48000.0;
    const auto key = [] (const fa::dsp::EngineParams& e)
    { return std::tuple (e.modelA, e.modelB, e.blend, e.cutoffHz, e.resonance, e.response, e.slope, e.mix, e.oversamplingStages, e.routing, e.offsetB, e.responseB); };
    if (juce::exactlyEqual (shownRate, sr) && key (p) == key (shown)) return;
    shown = p; shownRate = sr;
    display.update (p, sr);

    static const char* names[] { "12", "18", "24", "36" };
    const auto eff = fa::dsp::effectiveSlope (p.modelA, p.slope);
    const bool hp6 = p.modelA == fa::dsp::FilterModel::KorgMs20 && p.response > 1.5 && p.response < 2.5;
    slopeNote.setText ("Active in A: " + String (hp6 ? "6" : names[(int) eff]) + " dB/oct", dontSendNotification);
}

// Mat metal: blag preliv, fine horizontalne brusene linije i srafovi. Crta se samo kad se promijeni velicina ili stranica.
void FilterArchitectEditor::drawBackground (Graphics& g)
{
    const int height = shownClassic ? kClassicH : kH;
    const auto brushed = [&g] (Rectangle<float> r, Colour top, Colour bottom, float strength, int seed)
    {
        g.setGradientFill (ColourGradient::vertical (top, r.getY(), bottom, r.getBottom()));
        g.fillRect (r);
        Random rnd (seed);
        for (float y = r.getY(); y < r.getBottom(); y += 1.0f)
        {
            g.setColour ((rnd.nextBool() ? Colours::white : Colours::black).withAlpha (rnd.nextFloat() * strength));
            g.fillRect (r.getX(), y, r.getWidth(), 1.0f);
        }
    };
    brushed ({ 0, 0, (float) kW, (float) height }, Colour (0xff292c2e), Colour (0xff1b1d1f), 0.035f, 1);

    const auto screw = [&g] (float x, float y, float turn)
    {
        const auto r = Rectangle<float> (7.0f, 7.0f).withCentre ({ x, y });
        g.setColour (Colours::black.withAlpha (0.5f)); g.fillEllipse (r.expanded (0.8f).translated (0.0f, 0.6f));
        g.setGradientFill (ColourGradient (Colour (0xff8d9294), r.getX(), r.getY(), Colour (0xff4a4e51), r.getRight(), r.getBottom(), false));
        g.fillEllipse (r);
        g.setColour (Colour (0xff1c1e20));
        g.drawLine (Line<float>::fromStartAndAngle ({ x, y }, 2.6f, turn), 1.0f);
        g.drawLine (Line<float>::fromStartAndAngle ({ x, y }, 2.6f, turn + MathConstants<float>::pi), 1.0f);
    };
    const auto panel = [&] (const Rectangle<int>& b)
    {
        const auto r = b.toFloat();
        g.setColour (Colours::black.withAlpha (0.35f)); g.fillRoundedRectangle (r.translated (0.0f, 1.5f).expanded (1.0f), 6.0f);
        {
            Graphics::ScopedSaveState clip (g);
            Path shape; shape.addRoundedRectangle (r, 5.0f); g.reduceClipRegion (shape);
            brushed (r, Colour (0xff33373a), Colour (0xff272a2c), 0.03f, b.getX() + b.getY());
        }
        g.setColour (Colours::black.withAlpha (0.55f)); g.drawRoundedRectangle (r.reduced (0.5f), 5.0f, 1.0f);
        g.setColour (Colours::white.withAlpha (0.09f)); g.drawLine (r.getX() + 5, r.getY() + 1.5f, r.getRight() - 5, r.getY() + 1.5f, 1.0f);
        screw (r.getX() + 7, r.getY() + 7, 0.4f);      screw (r.getRight() - 7, r.getY() + 7, 1.9f);
        screw (r.getX() + 7, r.getBottom() - 7, 2.6f); screw (r.getRight() - 7, r.getBottom() - 7, 1.1f);
    };

    panel (kSetup); panel (kFilter);
    g.setColour (col::text);
    g.setFont (FontOptions (24.0f, Font::bold));
    g.drawText ("Filter Architect", 22, 14, 210, 34, Justification::centredLeft);
    g.setColour (col::terracotta);
    g.fillRect (22, 47, 40, 2);
    if (shownClassic) return;
    if (page == Page::Sequencer) { panel (kSequencer); return; }
    if (page == Page::Motion)
    {
        panel (kStereo); panel (kGenerative); panel (kRandom);
        g.setColour (col::text);
        g.setFont (FontOptions (16.0f, Font::bold));
        g.drawText ("Stereo", kStereo.getX() + 14, 492, 120, 22, Justification::centredLeft);
        g.drawText ("Generative", kGenerative.getX() + 14, 492, 120, 22, Justification::centredLeft);
        g.drawText ("Randomize", kRandom.getX() + 14, 492, 120, 22, Justification::centredLeft);
        return;
    }
    if (page == Page::Spectral)
    {
        panel (kSequencer);
        g.setColour (col::text);
        g.setFont (FontOptions (16.0f, Font::bold));
        g.drawText ("Spectral", 34, 492, 80, 22, Justification::centredLeft);
        return;
    }
    if (page == Page::Drive)
    {
        panel (kFeedback); panel (kSaturation);
        g.setColour (col::text);
        g.setFont (FontOptions (16.0f, Font::bold));
        g.drawText ("Feedback", kFeedback.getX() + 14, 492, 120, 22, Justification::centredLeft);
        g.drawText ("Saturation", kSaturation.getX() + 14, 492, 120, 22, Justification::centredLeft);
        return;
    }

    panel (kLfo[0]); panel (kLfo[1]); panel (kMatrix);
    g.setColour (col::text);
    g.setFont (FontOptions (16.0f, Font::bold));
    g.drawText ("LFO 1", kLfo[0].getX() + 14, 492, 80, 22, Justification::centredLeft);
    g.drawText ("LFO 2", kLfo[1].getX() + 14, 492, 80, 22, Justification::centredLeft);
    g.drawText ("Modulation", kMatrix.getX() + 14, 492, 120, 22, Justification::centredLeft);

    g.setFont (FontOptions (13.0f));
    g.setColour (col::quiet);
    g.drawText ("Source", 612, 518, 90, 18, Justification::centredLeft);
    g.drawText ("Destination", 750, 518, 100, 18, Justification::centredLeft);
    g.drawText ("Amount", 892, 518, 100, 18, Justification::centredLeft);
    g.drawText ("Scale by", 1024, 518, 90, 18, Justification::centredLeft);

}

void FilterArchitectEditor::paint (Graphics& g)
{
    const float scale = (float) getWidth() / kW, dpi = g.getInternalContext().getPhysicalPixelScaleFactor();
    const int w = roundToInt ((float) getWidth() * dpi), h = roundToInt ((float) getHeight() * dpi);
    if (background.getWidth() != w || background.getHeight() != h)
    {
        background = Image (Image::RGB, jmax (1, w), jmax (1, h), false);
        Graphics b (background);
        b.addTransform (AffineTransform::scale (scale * dpi));
        drawBackground (b);
    }
    g.drawImage (background, getLocalBounds().toFloat());

    if (shownClassic || page != Page::Modulation) return;
    g.addTransform (AffineTransform::scale (scale));
    for (int i = 0; i < fa::dsp::kNumModSlots; ++i)
    {
        const float y = (float) (kRowY + i * kRowH) + 13.0f, a = rows[i].activity;
        g.setColour (a > 0.0f ? col::lamp.withAlpha (jlimit (0.25f, 1.0f, a)) : col::edge);
        g.drawArrow ({ 719.0f, y, 741.0f, y }, a > 0.0f ? 2.5f : 1.25f, 8.0f, 7.0f);
    }
}

void FilterArchitectEditor::resized()
{
    background = {};
    content.setTransform (AffineTransform::scale ((float) getWidth() / kW));
    content.setBounds (0, 0, kW, kH);
    for (auto* pg : { &modulationPage, &sequencerPage, &drivePage, &spectralPage, &motionPage }) pg->setBounds (0, 0, kW, kH);
    modulationTab.setBounds (20, 444, 120, 30);
    sequencerTab.setBounds (146, 444, 120, 30);
    driveTab.setBounds (272, 444, 150, 30);
    spectralTab.setBounds (428, 444, 120, 30);
    motionTab.setBounds (554, 444, 150, 30);
    layoutSequencerPage();
    layoutDrivePage();
    layoutSpectralPage();
    layoutMotionPage();
    limiter.button.setBounds (940, 18, 90, 26);
    limiterNote.setBounds (872, 18, 66, 26);
    presetPrevious.setBounds (246, 17, 28, 28); presetName.setBounds (278, 17, 290, 28); presetNext.setBounds (572, 17, 28, 28);
    presetSave.setBounds (610, 17, 60, 28); presetMore.setBounds (674, 17, 40, 28); viewButton.setBounds (740, 17, 120, 28);
    bypass.button.setBounds (1040, 18, 96, 26);

    const auto choice = [] (Choice& c, int x, int y, int w) { c.label.setBounds (x - 4, y, w, 18); c.box.setBounds (x, y + 19, w, 28); };
    choice (modelA, 34, 70, 198); choice (modelB, 34, 128, 198); choice (routing, 34, 186, 198); choice (slope, 34, 244, 198);
    slopeNote.setBounds (30, 293, 198, 18);
    choice (quality, 34, 318, 198);

    const auto knob = [] (Knob& k, int cx, int cy, int d)   // cx, cy = centar dugmeta
    {
        const int w = jmax (84, d);
        k.label.setBounds (cx - 45, cy - d / 2 - 21, 90, 18);
        k.slider.setBounds (cx - w / 2, cy - d / 2, w, d + 20);
    };
    display.setBounds (270, 72, 848, 186);
    knob (cutoff, 324, 344, 108);
    knob (resonance, 424, 344, 82); knob (drive, 510, 344, 82); knob (response, 594, 344, 72);
    knob (blend, 690, 344, 72); knob (offsetB, 774, 344, 72); knob (responseB, 858, 344, 72);
    knob (input, 930, 344, 54); knob (output, 992, 344, 54); knob (mix, 1052, 344, 54);
    knob (keyTrack, 140, 388, 32);
    keyTrack.label.setBounds (34, 379, 74, 18);
    if (shownClassic)
    {
        slope.label.setBounds (30, 128, 198, 18); slope.box.setBounds (34, 147, 198, 28); slopeNote.setBounds (30, 177, 198, 18);
        classicNote.setBounds (30, 206, 206, 90);
        knob (cutoff, 340, 344, 108); knob (resonance, 470, 344, 90); knob (drive, 586, 344, 90); knob (response, 702, 344, 82);
        knob (classicRate, 822, 344, 70); knob (classicAmount, 922, 344, 70);
        knob (output, 1012, 344, 58); knob (mix, 1086, 344, 58);
    }

    for (int i = 0; i < 2; ++i)
    {
        auto& l = lfos[i];
        const int x = kLfo[i].getX() + 14;
        l.sync.button.setBounds (x + 60, 492, 62, 22);
        l.unipolar.button.setBounds (x + 126, 492, 82, 22);
        l.display.setBounds (x, 520, 248, 84);
        choice (l.shape, x, 610, 136); choice (l.division, x + 146, 610, 102);
        int cx = x + 31;
        for (auto* k : { &l.rate, &l.depth, &l.glide, &l.phase }) { knob (*k, cx, 724, 52); cx += 62; }
    }
    lfo2Link.button.setBounds (kLfo[1].getX() + 14, 772, 100, 22);

    for (int i = 0; i < fa::dsp::kNumModSlots; ++i)
    {
        auto& r = rows[i];
        const int y = kRowY + i * kRowH;
        r.source.box.setBounds (610, y, 104, 26);
        r.dest.box.setBounds (748, y, 134, 26);
        r.amount.setBounds (890, y, 124, 26);
        r.scale.box.setBounds (1022, y, 96, 26);
    }
}
