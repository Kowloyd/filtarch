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
    l.add (std::make_unique<AudioParameterFloat> (pid (id::blend), "Model Morph", NormalisableRange<float> (0, 1), 0.0f, pct));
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
    return l;
}

Reader::Reader (AudioProcessorValueTreeState& s)
{
    const auto g = [&s] (const char* n) { auto* p = s.getRawParameterValue (n); jassert (p != nullptr); return p; };
    modelA = g (id::modelA); modelB = g (id::modelB); blend = g (id::blend); cutoff = g (id::cutoff);
    resonance = g (id::resonance); drive = g (id::drive); response = g (id::response); slope = g (id::slope);
    input = g (id::input); output = g (id::output); mix = g (id::mix); quality = g (id::quality); bypass = g (id::bypass);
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
    return e;
}
}
