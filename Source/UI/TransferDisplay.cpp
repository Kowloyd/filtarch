#include "TransferDisplay.h"
#include "HardwareLookAndFeel.h"

namespace fa::ui
{
using namespace juce;

void TransferDisplay::update (const fa::dsp::SaturationParams& p, float driveMod, float characterMod)
{
    const float d = jlimit (0.0f, 36.0f, (float) p.driveDb + driveMod), c = jlimit (0.0f, 1.0f, (float) p.character + characterMod), m = (float) p.mix;
    if (p.type == type && std::abs (d - driveDb) + std::abs (c - character) + std::abs (m - mix) < 0.003f) return;
    type = p.type; driveDb = d; character = c; mix = m;
    repaint();
}

void TransferDisplay::paint (Graphics& g)
{
    const auto r = getLocalBounds().toFloat();
    g.setColour (colours::screen);
    g.fillRoundedRectangle (r, 4.0f);
    g.setColour (colours::panel);
    g.drawHorizontalLine (roundToInt (r.getCentreY()), r.getX(), r.getRight());
    g.drawVerticalLine (roundToInt (r.getCentreX()), r.getY(), r.getBottom());

    const double drive = fa::dsp::dbToGain (driveDb), level = std::pow (drive, -0.4);
    const int n = jmax (2, getWidth());
    std::vector<double> y ((size_t) n);
    double top = 1.0;      // skala prati krivu, da nikad ne izadje iz okvira
    for (int i = 0; i < n; ++i)
    {
        const double x = 2.0 * i / (n - 1) - 1.0;
        const double wet = type == fa::dsp::SaturationType::Off ? x : level * fa::dsp::saturationCurve (type, drive * x, character);
        y[(size_t) i] = x + mix * (wet - x);
        top = jmax (top, std::abs (y[(size_t) i]));
    }
    Path path;
    for (int i = 0; i < n; ++i)
    {
        const float py = r.getCentreY() - (float) (y[(size_t) i] / top) * (r.getHeight() * 0.5f - 8.0f);
        if (i == 0) path.startNewSubPath (r.getX(), py); else path.lineTo (r.getX() + (float) i, py);
    }
    g.setColour (type == fa::dsp::SaturationType::Off ? colours::quiet : colours::lamp);
    g.strokePath (path, PathStrokeType (2.0f));
}
}
