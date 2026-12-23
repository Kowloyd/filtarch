#include "LfoDisplay.h"
#include "HardwareLookAndFeel.h"

namespace fa::ui
{
using namespace juce;

void LfoDisplay::update (const fa::dsp::LfoParams& p, float ph, float v)
{
    params = p; phase = ph; value = v;
    repaint();
}

void LfoDisplay::paint (Graphics& g)
{
    const auto r = getLocalBounds().toFloat();
    g.setColour (colours::screen);
    g.fillRoundedRectangle (r, 4.0f);
    const auto Y = [&r] (double v) { return (float) jmap (v, -1.0, 1.0, (double) r.getBottom() - 8.0, (double) r.getY() + 8.0); };
    g.setColour (colours::panel);
    g.drawHorizontalLine (roundToInt (Y (0.0)), r.getX(), r.getRight());

    Path path;
    const int n = jmax (2, getWidth());
    for (int i = 0; i < n; ++i)
    {
        double v = shape.shapeAt (params.shape, 2.0 * i / (n - 1) - 1.0e-9, 0.002, params.glide);
        if (params.unipolar) v = 0.5 * (v + 1.0);
        v *= params.depth;
        if (i == 0) path.startNewSubPath (r.getX(), Y (v)); else path.lineTo (r.getX() + (float) i, Y (v));
    }
    g.setColour (colours::lamp);
    g.strokePath (path, PathStrokeType (1.75f));

    // Random i S&H stalno daju nove vrijednosti, pa se kod njih pokazuje samo nivo na ivici.
    const bool random = params.shape == fa::dsp::LfoShape::Random || params.shape == fa::dsp::LfoShape::SampleHold;
    const float x = random ? r.getRight() - 6.0f : r.getX() + phase * 0.5f * r.getWidth();
    g.setColour (colours::text);
    g.fillEllipse (Rectangle<float> (8, 8).withCentre ({ x, Y (value) }));
}
}
