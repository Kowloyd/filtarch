#include "HardwareLookAndFeel.h"

namespace fa::ui
{
using namespace juce;

HardwareLookAndFeel::HardwareLookAndFeel()
{
    setColour (Slider::textBoxTextColourId, colours::text);
    setColour (Slider::textBoxOutlineColourId, Colours::transparentBlack);
    setColour (Slider::rotarySliderFillColourId, colours::lamp);
    setColour (Label::textColourId, colours::text);
    setColour (ComboBox::textColourId, colours::text);
    setColour (TextButton::buttonColourId, colours::knob);
    setColour (TextButton::buttonOnColourId, colours::edge);
    setColour (TextButton::textColourOffId, colours::text);
    setColour (TextButton::textColourOnId, colours::lamp);
    setColour (PopupMenu::backgroundColourId, colours::panel);
    setColour (PopupMenu::textColourId, colours::text);
    setColour (PopupMenu::highlightedBackgroundColourId, colours::edge);
    setColour (PopupMenu::highlightedTextColourId, colours::text);
    setColour (TooltipWindow::backgroundColourId, colours::screen);
    setColour (TooltipWindow::textColourId, colours::text);
}

void HardwareLookAndFeel::drawRotarySlider (Graphics& g, int x, int y, int w, int h, float pos, float a0, float a1, Slider& s)
{
    const auto area = Rectangle<int> (x, y, w, h).toFloat().reduced (4.0f);
    const float size = jmin (area.getWidth(), area.getHeight());
    const auto c = area.getCentre();
    const float r = size * 0.5f, angle = a0 + pos * (a1 - a0), track = jmax (2.0f, r * 0.06f);

    Path back, value;
    back.addCentredArc (c.x, c.y, r - track, r - track, 0, a0, a1, true);
    g.setColour (colours::edge);
    g.strokePath (back, PathStrokeType (track));

    // Bipolarni parametri pune luk od nule, ostali od minimuma.
    const float start = s.getMinimum() < 0 ? a0 + (float) s.valueToProportionOfLength (0.0) * (a1 - a0) : a0;
    value.addCentredArc (c.x, c.y, r - track, r - track, 0, jmin (start, angle), jmax (start, angle), true);
    g.setColour (s.findColour (Slider::rotarySliderFillColourId));
    g.strokePath (value, PathStrokeType (track));

    // Tacka pokazuje trenutnu vrijednost pod modulacijom.
    if (const auto m = s.getProperties()["mod"]; ! m.isVoid())
    {
        const float a = a0 + (float) m * (a1 - a0) - MathConstants<float>::halfPi;
        g.setColour (colours::text);
        g.fillEllipse (Rectangle<float> (track * 2.2f, track * 2.2f).withCentre (c + Point<float> (std::cos (a), std::sin (a)) * (r - track)));
    }

    const float k = r * 0.76f;
    const auto body = Rectangle<float> (k * 2, k * 2).withCentre (c);
    // Sjenka, nareckani rub i blago ispupcena kapa.
    g.setColour (Colours::black.withAlpha (0.35f));
    g.fillEllipse (body.translated (0.0f, k * 0.09f).expanded (1.0f));
    g.setGradientFill (ColourGradient (Colour (0xff3d4144), c.x, body.getY(), Colour (0xff0d0e0f), c.x, body.getBottom(), false));
    g.fillEllipse (body);
    if (k > 18.0f)
    {
        const int teeth = 36;
        g.setColour (Colours::black.withAlpha (0.45f));
        for (int i = 0; i < teeth; ++i)
        {
            const float a = angle + MathConstants<float>::twoPi * (float) i / (float) teeth;
            const Point<float> d (std::sin (a), -std::cos (a));
            g.drawLine ({ c + d * (k * 0.86f), c + d * (k * 0.98f) }, 1.0f);
        }
    }
    const auto cap = body.reduced (k * 0.17f);
    g.setGradientFill (ColourGradient (Colour (0xff2e3134), cap.getX(), cap.getY(), Colour (0xff141516), cap.getRight(), cap.getBottom(), false));
    g.fillEllipse (cap);
    g.setColour (Colours::white.withAlpha (0.10f));
    g.drawEllipse (cap.reduced (0.5f), 1.0f);

    if (s.getProperties().contains ("learn"))
    {
        g.setColour (colours::lamp);
        g.setFont (FontOptions (jmax (9.0f, k * 0.42f), Font::bold));
        g.drawText ("CC?", body, Justification::centred, false);
    }
    if (s.getProperties().contains ("locked"))      // mali katanac u sredini dugmeta
    {
        const float u = jmax (3.0f, k * 0.13f);
        g.setColour (colours::terracotta.brighter (0.3f));
        g.fillRoundedRectangle (c.x - u, c.y - u * 0.2f, u * 2.0f, u * 1.5f, 1.0f);
        Path shackle;
        shackle.addCentredArc (c.x, c.y - u * 0.2f, u * 0.65f, u * 0.9f, 0.0f, -MathConstants<float>::halfPi, MathConstants<float>::halfPi, true);
        g.strokePath (shackle, PathStrokeType (jmax (1.2f, u * 0.3f)));
    }

    Path pointer;
    pointer.addRoundedRectangle (-1.5f, -k + 3.0f, 3.0f, k * 0.42f, 1.5f);
    g.setColour (colours::text);
    g.fillPath (pointer, AffineTransform::rotation (angle).translated (c));
}

// Bipolarna traka za kolicinu modulacije: puni se od sredine.
void HardwareLookAndFeel::drawLinearSlider (Graphics& g, int x, int y, int w, int h, float pos, float, float, Slider::SliderStyle, Slider&)
{
    const auto r = Rectangle<int> (x, y, w, h).toFloat().reduced (0.5f);
    g.setColour (colours::knob);
    g.fillRoundedRectangle (r, 3.0f);
    const float mid = r.getCentreX(), p = jlimit (r.getX() + 1, r.getRight() - 1, pos);
    g.setColour (colours::terracotta.withAlpha (0.75f));
    g.fillRect (jmin (mid, p), r.getY() + 1, std::abs (p - mid), r.getHeight() - 2);
    g.setColour (colours::edge);
    g.drawVerticalLine (roundToInt (mid), r.getY(), r.getBottom());
    g.drawRoundedRectangle (r, 3.0f, 1.0f);
}

void HardwareLookAndFeel::drawToggleButton (Graphics& g, ToggleButton& b, bool, bool)
{
    auto area = b.getLocalBounds().toFloat();
    const auto lamp = area.removeFromLeft (area.getHeight()).withSizeKeepingCentre (12, 12);
    if (b.getToggleState())
    {
        g.setGradientFill (ColourGradient (colours::lamp.withAlpha (0.35f), lamp.getCentreX(), lamp.getCentreY(), colours::lamp.withAlpha (0.0f), lamp.getCentreX(), lamp.getCentreY() + 11.0f, true));
        g.fillEllipse (lamp.expanded (5.0f));
    }
    g.setColour (b.getToggleState() ? colours::lamp : colours::knob);
    g.fillEllipse (lamp);
    g.setColour (colours::edge);
    g.drawEllipse (lamp, 1.5f);
    g.setColour (colours::text);
    g.setFont (FontOptions (15.0f));
    g.drawText (b.getButtonText(), area, Justification::centredLeft);
}

void HardwareLookAndFeel::drawComboBox (Graphics& g, int w, int h, bool, int, int, int, int, ComboBox&)
{
    const auto r = Rectangle<int> (w, h).toFloat().reduced (0.5f);
    g.setColour (colours::knob);
    g.fillRoundedRectangle (r, 3.0f);
    g.setColour (colours::edge);
    g.drawRoundedRectangle (r, 3.0f, 1.0f);
    Path p;
    const float cx = (float) w - 15.0f, cy = (float) h * 0.5f;
    p.addTriangle (cx - 4, cy - 2, cx + 4, cy - 2, cx, cy + 4);
    g.setColour (colours::quiet);
    g.fillPath (p);
}

Label* HardwareLookAndFeel::createSliderTextBox (Slider& s)
{
    auto* l = LookAndFeel_V4::createSliderTextBox (s);
    l->setFont (FontOptions (15.0f));
    l->setColour (Label::backgroundColourId, Colours::transparentBlack);
    return l;
}
}
