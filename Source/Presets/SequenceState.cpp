#include "SequenceState.h"

namespace fa::presets
{
using namespace juce;
using namespace fa::dsp;

namespace
{
const Identifier kPattern { "PATTERN" }, kSequences { "SEQUENCES" };
// Trake se pamte po imenu, pa nova traka ne mijenja znacenje starih fajlova.
const char* const kLaneKeys[kNumSeqLanes] { "cutoff", "resonance", "drive", "response", "morph", "mod_depth", "feedback" };

template <typename Getter>
String join (Getter&& get)
{
    StringArray a;
    for (int i = 0; i < kMaxSteps; ++i) a.add (get (i));
    return a.joinIntoString (" ");
}
}

ValueTree patternToTree (const SequenceData& d)
{
    ValueTree t (kPattern);
    for (int l = 0; l < kNumSeqLanes; ++l)
        t.setProperty (kLaneKeys[l], join ([&] (int i) { return String (d[(size_t) i].value[(size_t) l], 5); }), nullptr);
    t.setProperty ("probability", join ([&] (int i) { return String (d[(size_t) i].probability, 5); }), nullptr);
    t.setProperty ("active", join ([&] (int i) { return String (d[(size_t) i].active ? 1 : 0); }), nullptr);
    t.setProperty ("transition", join ([&] (int i) { return String (d[(size_t) i].transition); }), nullptr);
    return t;
}

SequenceData patternFromTree (const ValueTree& t)
{
    SequenceData d;
    const auto list = [&t] (const Identifier& key) { return StringArray::fromTokens (t.getProperty (key).toString(), " ", ""); };
    const auto number = [] (const StringArray& a, int i, float fallback)
    {
        if (i >= a.size()) return fallback;
        const float v = a[i].getFloatValue();
        return std::isfinite (v) ? v : fallback;
    };
    for (int l = 0; l < kNumSeqLanes; ++l)
    {
        const auto a = list (kLaneKeys[l]);
        for (int i = 0; i < kMaxSteps; ++i) d[(size_t) i].value[(size_t) l] = jlimit (-1.0f, 1.0f, number (a, i, 0.0f));
    }
    const auto chance = list ("probability"), active = list ("active"), transition = list ("transition");
    for (int i = 0; i < kMaxSteps; ++i)
    {
        auto& s = d[(size_t) i];
        s.probability = jlimit (0.0f, 1.0f, number (chance, i, 1.0f));
        s.active = number (active, i, 1.0f) > 0.5f;
        s.transition = jlimit (0, 3, roundToInt (number (transition, i, 0.0f)));
    }
    return d;
}

void writeSequences (ValueTree& state, const SequenceStore (&stores)[2])
{
    state.removeChild (state.getChildWithName (kSequences), nullptr);
    ValueTree all (kSequences);
    for (const auto& s : stores) all.appendChild (patternToTree (s.get()), nullptr);
    state.appendChild (all, nullptr);
}

void readSequences (ValueTree& state, SequenceStore (&stores)[2])
{
    const auto all = state.getChildWithName (kSequences);
    for (int i = 0; i < 2; ++i) stores[i].set (patternFromTree (all.getChild (i)));
    state.removeChild (all, nullptr);
}

bool savePattern (const File& f, const SequenceData& d)
{
    const auto xml = patternToTree (d).createXml();
    return xml != nullptr && xml->writeTo (f);
}

bool loadPattern (const File& f, SequenceData& d)
{
    const auto xml = parseXML (f);
    if (xml == nullptr || ! xml->hasTagName (kPattern.toString())) return false;
    d = patternFromTree (ValueTree::fromXml (*xml));
    return true;
}
}
