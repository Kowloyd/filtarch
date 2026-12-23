#include "Parameters.h"

namespace fa::params
{
using namespace juce;

const StringArray& modelNames()
{
    // Neutralni nazivi: imena proizvodjaca su zasticeni znakovi.
    static const StringArray names { "Transistor Ladder", "Ladder 4012", "Cascade 4072", "State Variable",
                                     "OTA 3109", "Sallen-Key 20", "Clean Digital", "Diode Ladder" };
    return names;
}

const StringArray& shapeNames()
{
    static const StringArray n { "Sine", "Triangle", "Saw Up", "Saw Down", "Square", "Random", "Sample & Hold", "Complex" };
    jassert (n.size() == fa::dsp::kNumLfoShapes); return n;
}
const StringArray& divisionNames()
{
    static const StringArray n { "8 bars", "4 bars", "2 bars", "1 bar", "1/2 D", "1/2", "1/2 T", "1/4 D", "1/4", "1/4 T",
                                 "1/8 D", "1/8", "1/8 T", "1/16 D", "1/16", "1/16 T", "1/32", "1/64" };
    jassert (n.size() == fa::dsp::kNumDivisions); return n;
}
const StringArray& sourceNames()
{
    static const StringArray n { "Off", "LFO 1", "LFO 2" };
    jassert (n.size() == fa::dsp::kNumModSources); return n;
}
const StringArray& destNames()
{
    static const StringArray n { "None", "Cutoff", "Resonance", "Drive", "Response", "A/B Morph", "B Offset", "B Response",
                                 "Mix", "Output", "LFO 1 Rate", "LFO 2 Rate", "LFO 1 Depth", "LFO 2 Depth" };
    jassert (n.size() == fa::dsp::kNumModDests); return n;
}

AudioProcessorValueTreeState::ParameterLayout createLayout()
{
    AudioProcessorValueTreeState::ParameterLayout l;
    const auto pid = [] (const char* s) { return ParameterID { s, 1 }; };
    const auto pct = AudioParameterFloatAttributes()
        .withStringFromValueFunction ([] (float v, int) { return String (roundToInt (v * 100.0f)) + " %"; })
        .withValueFromStringFunction ([] (const String& t) { return t.getFloatValue() / 100.0f; });
    const auto db = AudioParameterFloatAttributes()
        .withStringFromValueFunction ([] (float v, int) { return String (v, 1) + " dB"; });
    const auto hz = AudioParameterFloatAttributes()
        .withStringFromValueFunction ([] (float v, int) { return v < 1000 ? String (v, 1) + " Hz" : String (v / 1000, 2) + " kHz"; })
        .withValueFromStringFunction ([] (const String& t) { return t.getFloatValue() * (t.containsIgnoreCase ("k") ? 1000.0f : 1.0f); });
    const auto resp = AudioParameterFloatAttributes()
        .withStringFromValueFunction ([] (float v, int)
        {
            static const char* n[] { "LP", "Notch", "HP", "BP" };
            const int a = jlimit (0, 3, (int) v); const int amount = roundToInt ((v - (float) a) * 100);
            if (amount == 0 || a == 3) return String (n[a]);
            if (amount == 100) return String (n[a + 1]);
            return String (n[a]) + ">" + n[a + 1] + " " + String (amount);
        })
        .withValueFromStringFunction ([] (const String& t)
        {
            const auto u = t.trim().toUpperCase();
            const float b = u.startsWith ("LP") ? 0.0f : u.startsWith ("N") ? 1.0f : u.startsWith ("HP") ? 2.0f : u.startsWith ("BP") ? 3.0f : -1.0f;
            if (b < 0) return jlimit (0.0f, 3.0f, t.getFloatValue());
            return jlimit (0.0f, 3.0f, b + (u.contains (">") ? u.fromLastOccurrenceOf (" ", false, false).getFloatValue() / 100.0f : 0.0f));
        });
    // Logaritamski opseg: jednak pomak = jednak broj oktava.
    const NormalisableRange<float> freq (20.0f, 20000.0f,
        [] (float a, float b, float t) { return a * std::pow (b / a, t); },
        [] (float a, float b, float v) { return std::log (v / a) / std::log (b / a); },
        [] (float a, float b, float v) { return jlimit (a, b, v); });

    l.add (std::make_unique<AudioParameterChoice> (pid (id::modelA), "Model A", modelNames(), 0));
    l.add (std::make_unique<AudioParameterChoice> (pid (id::modelB), "Model B", modelNames(), 3));
    l.add (std::make_unique<AudioParameterFloat> (pid (id::blend), "A/B Morph", NormalisableRange<float> (0, 1), 0.0f, pct));
    l.add (std::make_unique<AudioParameterFloat> (pid (id::cutoff), "Cutoff", freq, 1000.0f, hz));
    l.add (std::make_unique<AudioParameterFloat> (pid (id::resonance), "Resonance", NormalisableRange<float> (0, 1), 0.2f, pct));
    l.add (std::make_unique<AudioParameterFloat> (pid (id::drive), "Drive", NormalisableRange<float> (0, 36), 0.0f, db));
    l.add (std::make_unique<AudioParameterFloat> (pid (id::response), "Response", NormalisableRange<float> (0, 3), 0.0f, resp));
    l.add (std::make_unique<AudioParameterChoice> (pid (id::slope), "Slope", StringArray { "12 dB", "18 dB", "24 dB", "36 dB" }, 2));
    l.add (std::make_unique<AudioParameterFloat> (pid (id::input), "Input", NormalisableRange<float> (-24, 24), 0.0f, db));
    l.add (std::make_unique<AudioParameterFloat> (pid (id::output), "Output", NormalisableRange<float> (-24, 24), 0.0f, db));
    l.add (std::make_unique<AudioParameterFloat> (pid (id::mix), "Mix", NormalisableRange<float> (0, 1), 1.0f, pct));
    l.add (std::make_unique<AudioParameterChoice> (pid (id::quality), "Oversampling", StringArray { "2x", "4x", "8x" }, 1,
                                                   AudioParameterChoiceAttributes().withAutomatable (false)));
    l.add (std::make_unique<AudioParameterBool> (pid (id::bypass), "Bypass", false));

    // Dodato u 0.4.0 (versionHint 2).
    const auto pid2 = [] (const String& s) { return ParameterID { s, 2 }; };
    const auto fixed = AudioParameterChoiceAttributes().withAutomatable (false);   // veze nisu za automatizaciju
    const auto semis = AudioParameterFloatAttributes()
        .withStringFromValueFunction ([] (float v, int) { return (v > 0 ? "+" : "") + String (v, 1) + " st"; });
    const auto degrees = AudioParameterFloatAttributes()
        .withStringFromValueFunction ([] (float v, int) { return String (roundToInt (v * 360.0f)) + " deg"; })
        .withValueFromStringFunction ([] (const String& t) { return t.getFloatValue() / 360.0f; });
    const auto rate = AudioParameterFloatAttributes()
        .withStringFromValueFunction ([] (float v, int) { return v < 10 ? String (v, 2) + " Hz" : v < 1000 ? String (v, 1) + " Hz" : String (v / 1000, 2) + " kHz"; })
        .withValueFromStringFunction ([] (const String& t) { return t.getFloatValue() * (t.containsIgnoreCase ("k") ? 1000.0f : 1.0f); });
    const NormalisableRange<float> rateRange (0.01f, 2000.0f,
        [] (float a, float b, float t) { return a * std::pow (b / a, t); },
        [] (float a, float b, float v) { return std::log (v / a) / std::log (b / a); },
        [] (float a, float b, float v) { return jlimit (a, b, v); });

    l.add (std::make_unique<AudioParameterChoice> (pid2 (id::routing), "Routing", StringArray { "Parallel", "Serial" }, 0));
    l.add (std::make_unique<AudioParameterFloat> (pid2 (id::offsetB), "B Offset", NormalisableRange<float> (-48, 48), 0.0f, semis));
    l.add (std::make_unique<AudioParameterFloat> (pid2 (id::responseB), "B Response", NormalisableRange<float> (0, 3), 0.0f, resp));

    for (int i = 0; i < 2; ++i)
    {
        const String n = "LFO " + String (i + 1) + " ";
        l.add (std::make_unique<AudioParameterFloat> (pid2 (id::lfo (i, "rate")), n + "Rate", rateRange, i == 0 ? 1.0f : 0.2f, rate));
        l.add (std::make_unique<AudioParameterFloat> (pid2 (id::lfo (i, "depth")), n + "Depth", NormalisableRange<float> (0, 1), 1.0f, pct));
        l.add (std::make_unique<AudioParameterFloat> (pid2 (id::lfo (i, "glide")), n + "Glide", NormalisableRange<float> (0, 1), 0.0f, pct));
        l.add (std::make_unique<AudioParameterFloat> (pid2 (id::lfo (i, "phase")), n + "Phase", NormalisableRange<float> (0, 1), 0.0f, degrees));
        l.add (std::make_unique<AudioParameterChoice> (pid2 (id::lfo (i, "shape")), n + "Shape", shapeNames(), 0));
        l.add (std::make_unique<AudioParameterBool> (pid2 (id::lfo (i, "sync")), n + "Sync", false));
        l.add (std::make_unique<AudioParameterChoice> (pid2 (id::lfo (i, "division")), n + "Division", divisionNames(), 8));
        l.add (std::make_unique<AudioParameterBool> (pid2 (id::lfo (i, "unipolar")), n + "Unipolar", false));
    }
    l.add (std::make_unique<AudioParameterBool> (pid2 (id::lfo2Link), "LFO 2 Link", false));

    for (int i = 0; i < fa::dsp::kNumModSlots; ++i)
    {
        const String n = "Mod " + String (i + 1) + " ";
        l.add (std::make_unique<AudioParameterChoice> (pid2 (id::mod (i, "source")), n + "Source", sourceNames(), i == 0 ? 1 : 0, fixed));
        l.add (std::make_unique<AudioParameterChoice> (pid2 (id::mod (i, "dest")), n + "Destination", destNames(), i == 0 ? 1 : 0, fixed));
        l.add (std::make_unique<AudioParameterFloat> (pid2 (id::mod (i, "amount")), n + "Amount", NormalisableRange<float> (-1, 1), 0.0f, pct));
        l.add (std::make_unique<AudioParameterChoice> (pid2 (id::mod (i, "scale")), n + "Scale", sourceNames(), 0, fixed));
    }
    return l;
}

Reader::Reader (AudioProcessorValueTreeState& s)
{
    const auto g = [&s] (const String& n) { auto* p = s.getRawParameterValue (n); jassert (p != nullptr); return p; };
    modelA = g (id::modelA); modelB = g (id::modelB); blend = g (id::blend); cutoff = g (id::cutoff);
    resonance = g (id::resonance); drive = g (id::drive); response = g (id::response); slope = g (id::slope);
    input = g (id::input); output = g (id::output); mix = g (id::mix); quality = g (id::quality); bypass = g (id::bypass);
    routing = g (id::routing); offsetB = g (id::offsetB); responseB = g (id::responseB); lfo2Link = g (id::lfo2Link);
    for (int i = 0; i < 2; ++i)
        lfos[i] = { g (id::lfo (i, "rate")), g (id::lfo (i, "depth")), g (id::lfo (i, "glide")), g (id::lfo (i, "phase")),
                    g (id::lfo (i, "shape")), g (id::lfo (i, "sync")), g (id::lfo (i, "division")), g (id::lfo (i, "unipolar")) };
    for (int i = 0; i < fa::dsp::kNumModSlots; ++i)
        slots[i] = { g (id::mod (i, "source")), g (id::mod (i, "dest")), g (id::mod (i, "amount")), g (id::mod (i, "scale")) };
}

fa::dsp::EngineParams Reader::read() const noexcept
{
    const auto f = [] (const std::atomic<float>* p) { return (double) p->load (std::memory_order_relaxed); };
    const auto i = [&f] (const std::atomic<float>* p) { return (int) std::lround (f (p)); };
    fa::dsp::EngineParams e;
    e.modelA = (fa::dsp::FilterModel) i (modelA); e.modelB = (fa::dsp::FilterModel) i (modelB);
    e.blend = f (blend); e.cutoffHz = f (cutoff); e.resonance = f (resonance); e.driveDb = f (drive);
    e.response = f (response); e.slope = (fa::dsp::Slope) i (slope); e.inputDb = f (input); e.outputDb = f (output);
    e.mix = f (mix); e.oversamplingStages = i (quality) + 1; e.bypass = f (bypass) > 0.5;
    e.routing = (fa::dsp::FilterRouting) i (routing); e.offsetB = f (offsetB); e.responseB = f (responseB);
    e.mod.lfo2Linked = f (lfo2Link) > 0.5;
    for (int n = 0; n < 2; ++n)
    {
        const auto& s = lfos[n]; auto& d = e.mod.lfo[n];
        d.rateHz = f (s.rate); d.depth = f (s.depth); d.glide = f (s.glide); d.phase = f (s.phase);
        d.shape = (fa::dsp::LfoShape) i (s.shape); d.sync = f (s.sync) > 0.5;
        d.division = i (s.division); d.unipolar = f (s.unipolar) > 0.5;
    }
    for (int n = 0; n < fa::dsp::kNumModSlots; ++n)
    {
        const auto& s = slots[n];
        e.mod.slots[(size_t) n] = { (fa::dsp::ModSource) i (s.source), (fa::dsp::ModDest) i (s.dest), f (s.amount), (fa::dsp::ModSource) i (s.scale) };
    }
    return e;
}
}
