#include "SpectrumDisplay.h"
#include "HardwareLookAndFeel.h"

namespace fa::ui
{
using namespace juce;

void SpectrumDisplay::update (const fa::dsp::SpectrumTelemetry& t, bool active, bool frozen, float hz)
{
    bool changed = active != on || frozen != freeze || std::abs (hz - position) > 0.002f * position;
    on = active; freeze = frozen; position = hz;
    for (size_t i = 0; i < shown.size(); ++i)
    {
        const float target = on ? jlimit (kFloor, 6.0f, t.level[i].load (std::memory_order_relaxed)) : kFloor;
        const float next = target > shown[i] ? target : jmax (target, shown[i] - 2.5f);     // brzo gore, polako dolje
        changed = changed || std::abs (next - shown[i]) > 0.1f;
        shown[i] = next;
    }
    if (changed) repaint();
}

void SpectrumDisplay::paint (Graphics& g)
{
    const auto r = getLocalBounds().toFloat();
    g.setColour (colours::screen);
    g.fillRoundedRectangle (r, 4.0f);
    const auto X = [&r] (double hz) { return r.getX() + r.getWidth() * (float) (std::log10 (hz / 20.0) / 3.0); };
    const auto Y = [&r] (float db) { return jmap (db, kFloor, 6.0f, r.getBottom() - 2.0f, r.getY() + 4.0f); };

    g.setFont (FontOptions (12.0f));
    for (int hz : { 100, 1000, 10000 })
    {
        g.setColour (colours::panel); g.drawVerticalLine (roundToInt (X (hz)), r.getY(), r.getBottom());
        g.setColour (colours::quiet);
        g.drawText (hz < 1000 ? String (hz) : String (hz / 1000) + "k", roundToInt (X (hz)) + 4, getHeight() - 18, 40, 14, Justification::left);
    }
    if (! on)
    {
        g.setFont (FontOptions (15.0f));
        g.setColour (colours::quiet);
        g.drawText ("Spectral processing is off", getLocalBounds(), Justification::centred);
        return;
    }

    Path line;
    for (int i = 0; i < kBands; ++i)
    {
        const float x = r.getX() + r.getWidth() * ((float) i + 0.5f) / (float) kBands, y = Y (shown[(size_t) i]);
        if (i == 0) line.startNewSubPath (r.getX(), y);
        line.lineTo (x, y);
    }
    line.lineTo (r.getRight(), Y (shown.back()));
    Path fill (line);
    fill.lineTo (r.getRight(), r.getBottom()); fill.lineTo (r.getX(), r.getBottom()); fill.closeSubPath();
    const auto colour = freeze ? colours::text : colours::lamp;
    g.setColour (colour.withAlpha (0.18f)); g.fillPath (fill);
    g.setColour (colour);                   g.strokePath (line, PathStrokeType (1.75f));
    g.setColour (colours::terracotta);
    g.drawVerticalLine (roundToInt (X (jlimit (20.0f, 20000.0f, position))), r.getY(), r.getBottom());
}
}
