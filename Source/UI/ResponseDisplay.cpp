#include "ResponseDisplay.h"
#include "HardwareLookAndFeel.h"

namespace fa::ui
{
using namespace juce;

ResponseDisplay::ResponseDisplay() : data ((size_t) kSize * 2), curve (240, 0.0f) {}

void ResponseDisplay::update (const fa::dsp::EngineParams& p, double sampleRate)
{
    const double sr = sampleRate * (1 << p.oversamplingStages);
    fa::dsp::FilterVoice a, b;
    a.setModel (p.modelA); b.setModel (p.modelB);
    fa::dsp::FilterParams f;
    f.cutoffHz = p.cutoffHz;
    f.resonance = jmin (p.resonance, 0.9);    // iznad toga filter oscilira i nema stacionaran odziv
    f.response = fa::dsp::ResponseWeights::fromPosition (p.response);
    f.slope = p.slope;
    a.setParams (f, sr);
    f.cutoffHz = jlimit (10.0, 22000.0, p.cutoffHz * std::exp2 (p.offsetB / 12.0));
    f.response = fa::dsp::ResponseWeights::fromPosition (p.responseB);
    b.setParams (f, sr);
    const bool serial = p.routing == fa::dsp::FilterRouting::Serial;

    constexpr double amp = 0.05;
    std::fill (data.begin(), data.end(), 0.0f);
    for (int i = 0; i < kSize; ++i)
    {
        const double x = i == 0 ? amp : 0.0;
        double y = a.process (x);
        if (p.blend > 0.0) y += p.blend * (b.process (serial ? y : x) - y);
        y = x + p.mix * (y - x);
        const double fade = i < kSize / 2 ? 1.0 : 0.5 + 0.5 * std::cos (fa::dsp::kPi * (i - kSize / 2) / (kSize / 2));
        data[(size_t) i] = (float) (y * fade / amp);
    }
    fft.performFrequencyOnlyForwardTransform (data.data(), true);
    for (size_t i = 0; i < curve.size(); ++i)
    {
        const double hz = 20.0 * std::pow (1000.0, (double) i / (double) (curve.size() - 1));
        const double bin = jmin (hz * kSize / sr, kSize / 2 - 2.0);
        const auto n = (size_t) bin; const auto frac = (float) (bin - (double) n);
        curve[i] = Decibels::gainToDecibels (data[n] + frac * (data[n + 1] - data[n]), -120.0f);
    }
    cutoff = (float) p.cutoffHz;
    repaint();
}

void ResponseDisplay::setLiveCutoff (float hz)
{
    if (std::abs (hz - live) < 0.002f * jmax (1.0f, live)) return;
    live = hz; repaint();
}

void ResponseDisplay::paint (Graphics& g)
{
    const auto r = getLocalBounds().toFloat();
    g.setColour (colours::screen);
    g.fillRoundedRectangle (r, 4.0f);
    const auto X = [&r] (double hz) { return r.getX() + r.getWidth() * (float) (std::log10 (hz / 20.0) / 3.0); };
    const auto Y = [&r] (float db) { return jmap (jlimit (kMinDb, kMaxDb, db), kMaxDb, kMinDb, r.getY() + 4, r.getBottom() - 4); };

    g.setFont (FontOptions (12.0f));
    for (int hz : { 100, 1000, 10000 })
    {
        g.setColour (colours::panel); g.drawVerticalLine (roundToInt (X (hz)), r.getY(), r.getBottom());
        g.setColour (colours::quiet);
        g.drawText (hz < 1000 ? String (hz) : String (hz / 1000) + "k", roundToInt (X (hz)) + 4, getHeight() - 18, 40, 14, Justification::left);
    }
    for (int db : { 24, 0, -24, -48 })
    {
        g.setColour (db == 0 ? colours::edge : colours::panel); g.drawHorizontalLine (roundToInt (Y ((float) db)), r.getX(), r.getRight());
        g.setColour (colours::quiet);
        g.drawText (String (db) + " dB", 6, roundToInt (Y ((float) db)) - 15, 50, 14, Justification::left);
    }
    Path p;
    for (size_t i = 0; i < curve.size(); ++i)
    {
        const float x = r.getX() + r.getWidth() * (float) i / (float) (curve.size() - 1), y = Y (curve[i]);
        if (i == 0) p.startNewSubPath (x, y); else p.lineTo (x, y);
    }
    if (live > 0.0f)
    {
        g.setColour (colours::text.withAlpha (0.5f));
        g.drawVerticalLine (roundToInt (X (live)), r.getY(), r.getBottom());
    }
    g.setColour (colours::terracotta);
    g.drawVerticalLine (roundToInt (X (cutoff)), r.getY(), r.getBottom());
    g.setColour (colours::lamp);
    g.strokePath (p, PathStrokeType (2.0f, PathStrokeType::curved));
}
}
