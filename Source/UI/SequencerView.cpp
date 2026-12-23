#include "SequencerView.h"
#include "HardwareLookAndFeel.h"

namespace fa::ui
{
using namespace juce;
using namespace fa::dsp;

SequencerView::SequencerView (SequenceStore (&patterns)[2]) : stores (patterns)
{
    setTooltip ("Drag to draw values, double-click for zero. Below: step on or off, and its transition (- uses the global setting)");
}

void SequencerView::setPattern (int index) { pattern = jlimit (0, 1, index); repaint(); }
void SequencerView::setLane (int l) { lane = jlimit (0, kProbabilityView, l); repaint(); }

void SequencerView::setPlayback (int step, int steps, int loopStart, int loopEnd)
{
    // Isti redoslijed ogranicenja kao u Sequencer::firstStep i loopLength.
    const int count = jlimit (1, kMaxSteps, steps);
    const int f = jlimit (0, count - 1, loopStart), l = jlimit (f, count - 1, loopEnd);
    if (step == playing && count == numSteps && f == first && l == last) return;
    playing = step; numSteps = count; first = f; last = l;
    repaint();
}

int SequencerView::stepAt (int x) const noexcept
{
    return jlimit (0, numSteps - 1, x * numSteps / jmax (1, getWidth()));
}

SequencerView::Zone SequencerView::zoneAt (int y) const noexcept
{
    const int bottom = valueArea().getBottom();
    if (y < bottom) return Zone::Values;
    return y < bottom + kActiveRow ? Zone::Active : Zone::Transition;
}

void SequencerView::mouseDown (const MouseEvent& e)
{
    const int i = stepAt (e.x);
    dragZone = zoneAt (e.y);
    lastEdited = -1;
    if (dragZone == Zone::Values) { editValue (e.getPosition()); return; }
    if (dragZone == Zone::Active) { paintActive = ! store().active (i); store().setActive (i, paintActive); }
    else                          store().setTransition (i, (store().transition (i) + 1) % 4);
    repaint();
}

void SequencerView::mouseDrag (const MouseEvent& e)
{
    if (dragZone == Zone::Values) { editValue (e.getPosition()); return; }
    if (dragZone == Zone::Active) { store().setActive (stepAt (e.x), paintActive); repaint(); }
}

void SequencerView::mouseDoubleClick (const MouseEvent& e)
{
    if (zoneAt (e.y) != Zone::Values) return;
    if (lane == kProbabilityView) store().setProbability (stepAt (e.x), 1.0f);
    else                          store().setValue (stepAt (e.x), lane, 0.0f);
    repaint();
}

void SequencerView::editValue (Point<int> pos)
{
    const auto area = valueArea().reduced (0, 6);
    const float up = jlimit (0.0f, 1.0f, (float) (area.getBottom() - pos.y) / (float) jmax (1, area.getHeight()));
    float v = lane == kProbabilityView ? up : 2.0f * up - 1.0f;
    if (lane != kProbabilityView && std::abs (v) < 0.03f) v = 0.0f;    // lako pogadjanje nule

    // Brz potez misa preskace korake; popuni ih izmedju dvije tacke.
    const int now = stepAt (pos.x), from = lastEdited < 0 ? now : lastEdited;
    const int distance = std::abs (now - from);
    for (int n = 0; n <= distance; ++n)
    {
        const int i = from + (now >= from ? n : -n);
        const float value = distance == 0 ? v : lastValue + (v - lastValue) * (float) n / (float) distance;
        if (lane == kProbabilityView) store().setProbability (i, value);
        else                          store().setValue (i, lane, value);
    }
    lastEdited = now; lastValue = v;
    repaint();
}

void SequencerView::paint (Graphics& g)
{
    g.setColour (colours::screen);
    g.fillRoundedRectangle (getLocalBounds().toFloat(), 4.0f);

    const auto values = valueArea().reduced (0, 6).toFloat();
    const float width = (float) getWidth() / (float) numSteps;
    const float zero = lane == kProbabilityView ? values.getBottom() : values.getCentreY();
    const float activeTop = (float) valueArea().getBottom(), transitionTop = activeTop + (float) kActiveRow;
    const float numberTop = transitionTop + (float) kTransitionRow;
    static const char* const letters[] { "-", "S", "G", "M" };

    g.setFont (FontOptions (13.0f));
    for (int i = 0; i < numSteps; ++i)
    {
        const float x = (float) i * width;
        const bool inLoop = i >= first && i <= last, on = store().active (i), now = i == playing;
        const float alpha = inLoop ? 1.0f : 0.35f;

        if (now)             { g.setColour (colours::edge); g.fillRect (x, 0.0f, width, (float) getHeight()); }
        else if (i / 4 % 2)  { g.setColour (colours::panel.withAlpha (0.6f)); g.fillRect (x, 0.0f, width, (float) getHeight()); }

        const float v = lane == kProbabilityView ? store().probability (i) : store().value (i, lane);
        const float y = lane == kProbabilityView ? values.getBottom() - v * values.getHeight()
                                                 : zero - v * 0.5f * values.getHeight();
        const float gap = jmin (3.0f, width * 0.12f);
        g.setColour ((on ? colours::lamp : colours::quiet).withAlpha (alpha * (on ? 0.9f : 0.4f)));
        g.fillRect (x + gap, jmin (y, zero), width - 2.0f * gap, jmax (2.0f, std::abs (y - zero)));

        const auto lamp = Rectangle<float> (10.0f, 10.0f).withCentre ({ x + width * 0.5f, activeTop + (float) kActiveRow * 0.5f });
        g.setColour ((on ? colours::lamp : colours::knob).withMultipliedAlpha (alpha));
        g.fillEllipse (lamp);
        g.setColour (colours::quiet.withAlpha (alpha));
        g.drawEllipse (lamp, 1.0f);

        const auto cell = [x, width] (float top, int height) { return Rectangle<float> (x, top, width, (float) height).toNearestInt(); };
        const int transition = jlimit (0, 3, store().transition (i));
        g.setColour ((transition == 0 ? colours::quiet : colours::text).withAlpha (alpha));
        g.drawText (letters[transition], cell (transitionTop, kTransitionRow), Justification::centred, false);
        if (numSteps <= 16 || i % 4 == 0)
        {
            g.setColour (colours::quiet.withAlpha (alpha));
            g.drawText (String (i + 1), cell (numberTop, kNumberRow), Justification::centred, false);
        }
    }
    g.setColour (colours::quiet.withAlpha (0.6f));
    g.drawHorizontalLine (roundToInt (zero), 0.0f, (float) getWidth());
}
}
