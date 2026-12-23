#pragma once
#include <juce_gui_basics/juce_gui_basics.h>
#include "../DSP/Sequencer.h"

namespace fa::ui
{
// Mreza koraka. Gore su vrijednosti izabrane trake, ispod ukljucenost i prelaz svakog koraka.
class SequencerView final : public juce::Component, public juce::SettableTooltipClient
{
public:
    static constexpr int kProbabilityView = fa::dsp::kNumSeqLanes;

    explicit SequencerView (fa::dsp::SequenceStore (&patterns)[2]);

    void setPattern (int index);
    void setLane (int lane);                       // 0..5 ili kProbabilityView
    int  getPattern() const noexcept { return pattern; }
    int  getLane() const noexcept { return lane; }
    void setPlayback (int step, int steps, int loopStart, int loopEnd);

    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseDoubleClick (const juce::MouseEvent&) override;

private:
    enum class Zone { Values, Active, Transition };
    static constexpr int kActiveRow = 20, kTransitionRow = 22, kNumberRow = 16;

    fa::dsp::SequenceStore& store() const noexcept { return stores[pattern]; }
    juce::Rectangle<int> valueArea() const { return getLocalBounds().withTrimmedBottom (kActiveRow + kTransitionRow + kNumberRow); }
    int  stepAt (int x) const noexcept;
    Zone zoneAt (int y) const noexcept;
    void editValue (juce::Point<int>);

    fa::dsp::SequenceStore* stores;
    int pattern = 0, lane = 0, playing = -1, numSteps = 16, first = 0, last = 15, lastEdited = -1;
    float lastValue = 0.0f;
    Zone dragZone = Zone::Values;
    bool paintActive = true;
};
}
