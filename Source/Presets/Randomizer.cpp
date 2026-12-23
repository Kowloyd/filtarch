#include "Randomizer.h"

namespace fa::presets
{
using namespace juce;
namespace id = fa::params::id;

namespace
{
// Granice su uze od punog hoda: cuvaju sluh i ostavljaju zvuk upotrebljivim.
struct Rule { String key; RandomGroup group; float low, high; bool choice; };

const std::vector<Rule>& rules()
{
    static const std::vector<Rule> all = []
    {
        using G = RandomGroup;
        std::vector<Rule> r {
            { id::modelA, G::Filter, 0, 7, true },           { id::modelB, G::Filter, 0, 7, true },
            { id::routing, G::Filter, 0, 1, true },          { id::slope, G::Filter, 0, 3, true },
            { id::cutoff, G::Filter, 120, 8000, false },     { id::resonance, G::Filter, 0, 0.9f, false },
            { id::drive, G::Filter, 0, 20, false },          { id::response, G::Filter, 0, 3, false },
            { id::blend, G::Filter, 0, 1, false },           { id::offsetB, G::Filter, -24, 24, false },
            { id::responseB, G::Filter, 0, 3, false },
            { id::fbMode, G::Feedback, 0, 1, true },         { id::fbAmount, G::Feedback, -0.8f, 0.8f, false },
            { id::fbFrequency, G::Feedback, 40, 1500, false },{ id::fbTone, G::Feedback, 0.2f, 0.9f, false },
            { id::fbDrive, G::Feedback, 0, 18, false },      { id::fbStereo, G::Feedback, 0, 0.6f, false },
            { id::satType, G::Saturation, 0, 5, true },      { id::satDrive, G::Saturation, 0, 24, false },
            { id::satCharacter, G::Saturation, 0, 1, false },{ id::satTone, G::Saturation, -0.6f, 0.6f, false },
            { id::specPosition, G::Spectral, 80, 6000, false },{ id::specFocus, G::Spectral, 0, 0.8f, false },
            { id::specResonance, G::Spectral, 0, 0.8f, false },{ id::specShift, G::Spectral, -400, 400, false },
            { id::specDeform, G::Spectral, -0.7f, 0.7f, false },
            { id::seq ("steps"), G::Sequencer, 5, 32, false },{ id::seq ("direction"), G::Sequencer, 0, 4, true },
            { id::seq ("transition"), G::Sequencer, 0, 2, true },{ id::seq ("time"), G::Sequencer, 0.1f, 1, false },
            { id::seq ("swing"), G::Sequencer, 0, 0.6f, false },{ id::seq ("gate"), G::Sequencer, 0.4f, 1, false },
            { id::seq ("probability"), G::Sequencer, 0.6f, 1, false },{ id::seq ("humanize"), G::Sequencer, 0, 0.5f, false } };
        for (int i = 0; i < 2; ++i)
        {
            r.push_back ({ id::lfo (i, "rate"), G::Modulation, 0.05f, 8, false });
            r.push_back ({ id::lfo (i, "glide"), G::Modulation, 0, 1, false });
            r.push_back ({ id::lfo (i, "phase"), G::Modulation, 0, 1, false });
            r.push_back ({ id::lfo (i, "shape"), G::Modulation, 0, 7, true });
            r.push_back ({ id::lfo (i, "division"), G::Modulation, 3, 14, true });
        }
        for (int i = 0; i < 4; ++i)       // veze 5 do 8 ostaju korisniku
        {
            r.push_back ({ id::mod (i, "source"), G::Modulation, 1, 2, true });
            r.push_back ({ id::mod (i, "dest"), G::Modulation, 1, 7, true });      // Cutoff .. B Response
            r.push_back ({ id::mod (i, "amount"), G::Modulation, -0.5f, 0.5f, false });
        }
        return r;
    }();
    return all;
}

void apply (RangedAudioParameter& p, float normalised)
{
    if (std::abs (p.getValue() - normalised) < 1.0e-6f) return;
    p.beginChangeGesture();
    p.setValueNotifyingHost (normalised);
    p.endChangeGesture();
}
}

bool isRandomizable (const String& parameterID)
{
    return std::any_of (rules().begin(), rules().end(), [&] (const Rule& r) { return r.key == parameterID; });
}

void randomize (AudioProcessorValueTreeState& state, fa::dsp::SequenceStore& pattern, const RandomizeOptions& o, Random& rnd)
{
    const float intensity = jlimit (0.0f, 1.0f, o.intensity);
    if (intensity <= 0.0f) return;
    const auto selected = [&o] (RandomGroup g) { return o.everything || o.groups[(size_t) g]; };

    for (const auto& rule : rules())
    {
        auto* p = state.getParameter (rule.key);
        if (p == nullptr || ! selected (rule.group) || o.locked.contains (rule.key)) continue;

        if (rule.choice)
        {
            // Izbor nema "malu" promjenu, pa ga pomjeranje u opsegu ne dira.
            if (o.everything && rnd.nextFloat() < intensity)
                apply (*p, p->convertTo0to1 ((float) (roundToInt (rule.low) + rnd.nextInt (roundToInt (rule.high - rule.low) + 1))));
            continue;
        }
        const float now = p->getValue(), low = p->convertTo0to1 (rule.low), high = p->convertTo0to1 (rule.high);
        const float goal = o.everything ? low + rnd.nextFloat() * (high - low)
                                        : jlimit (jmin (low, now), jmax (high, now), now + (2.0f * rnd.nextFloat() - 1.0f) * o.range);
        apply (*p, jlimit (0.0f, 1.0f, now + intensity * (goal - now)));
    }

    if (! selected (RandomGroup::Sequencer)) return;
    const auto before = pattern.get();
    fa::dsp::LaneSelection lanes {};
    for (int l = 0; l < fa::dsp::kNumSeqLanes; ++l) lanes[(size_t) l] = state.getRawParameterValue (id::seqLane (l, "on"))->load() > 0.5f;
    auto after = fa::dsp::randomizePattern (before, lanes, (std::uint32_t) rnd.nextInt());
    const float amount = o.everything ? intensity : intensity * jlimit (0.0f, 1.0f, o.range);
    for (size_t i = 0; i < after.size(); ++i)
    {
        for (size_t l = 0; l < after[i].value.size(); ++l) after[i].value[l] = before[i].value[l] + amount * (after[i].value[l] - before[i].value[l]);
        if (amount < 0.5f) { after[i].active = before[i].active; after[i].probability = before[i].probability; }
    }
    pattern.set (after);
}
}
