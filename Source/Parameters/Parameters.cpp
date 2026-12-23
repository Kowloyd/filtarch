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
                                 "Mix", "Output", "LFO 1 Rate", "LFO 2 Rate", "LFO 1 Depth", "LFO 2 Depth", "Seq Amount",
                                 "Feedback", "Feedback Freq", "Saturation Drive", "Saturation Char",
                                 "Spectral Position", "Spectral Shift", "Spectral Deform", "Spectral Reso", "Spectral Mix",
                                 "Stereo Width" };
    jassert (n.size() == fa::dsp::kNumModDests); return n;
}

const StringArray& saturationNames()
{
    static const StringArray n { "Off", "Soft", "Clip", "Tube", "Diode", "Fold" };
    return n;
}
const StringArray& genTargetNames()
{
    static const StringArray n { "Cutoff", "Resonance", "Drive", "Response", "A/B Morph", "Feedback", "Spec Position", "Width" };
    jassert (n.size() == fa::dsp::kNumGenTargets); return n;
}
const StringArray& randomGroupNames()
{
    static const StringArray n { "Filter", "Modulation", "Sequencer", "Feedback", "Saturation", "Spectral" };
    return n;
}
const StringArray& laneNames()
{
    static const StringArray n { "Cutoff", "Resonance", "Drive", "Response", "A/B Morph", "Mod Depth", "Feedback" };
    jassert (n.size() == fa::dsp::kNumSeqLanes); return n;
}
namespace id
{
String seqLane (int lane, const char* name)
{
    static const char* const keys[] { "cutoff", "resonance", "drive", "response", "morph", "mod_depth", "feedback" };
    return String ("seq_") + keys[lane] + "_" + name;
}
String genTarget (int index)
{
    static const char* const keys[] { "cutoff", "resonance", "drive", "response", "morph", "feedback", "spec_position", "width" };
    return String ("gen_") + keys[index];
}
String randomGroup (int index)
{
    static const char* const keys[] { "filter", "modulation", "sequencer", "feedback", "saturation", "spectral" };
    return String ("rnd_") + keys[index];
}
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

    // Dodato u 0.5.0 (versionHint 3): sekvencer. Koraci nisu parametri, cuvaju se u stanju plugina.
    const auto pid3 = [] (const String& s) { return ParameterID { s, 3 }; };
    const NormalisableRange<float> stepRate (0.05f, 50.0f,
        [] (float a, float b, float t) { return a * std::pow (b / a, t); },
        [] (float a, float b, float v) { return std::log (v / a) / std::log (b / a); },
        [] (float a, float b, float v) { return jlimit (a, b, v); });
    const auto addPercent = [&] (const char* key, const char* name, float def)
    {
        l.add (std::make_unique<AudioParameterFloat> (pid3 (id::seq (key)), String ("Seq ") + name, NormalisableRange<float> (0.0f, 1.0f), def, pct));
    };
    const auto addSwitch = [&] (const String& key, const String& name, bool def)
    {
        l.add (std::make_unique<AudioParameterBool> (pid3 (key), name, def));
    };
    addSwitch (id::seq ("run"), "Seq Run", false);
    addSwitch (id::seq ("sync"), "Seq Sync", true);
    addSwitch (id::seq ("hold"), "Seq Hold", false);
    addSwitch (id::seq ("keep"), "Seq Keep Previous", true);
    addSwitch (id::seqReset, "Seq Reset", false);
    l.add (std::make_unique<AudioParameterInt> (pid3 (id::seq ("steps")), "Seq Steps", 1, fa::dsp::kMaxSteps, 16));
    l.add (std::make_unique<AudioParameterInt> (pid3 (id::seq ("loop_start")), "Seq Loop Start", 1, fa::dsp::kMaxSteps, 1));
    l.add (std::make_unique<AudioParameterInt> (pid3 (id::seq ("loop_end")), "Seq Loop End", 1, fa::dsp::kMaxSteps, fa::dsp::kMaxSteps));
    l.add (std::make_unique<AudioParameterFloat> (pid3 (id::seq ("rate")), "Seq Rate", stepRate, 4.0f, rate));
    l.add (std::make_unique<AudioParameterChoice> (pid3 (id::seq ("division")), "Seq Step Length", divisionNames(), 14));
    l.add (std::make_unique<AudioParameterChoice> (pid3 (id::seq ("direction")), "Seq Direction", StringArray { "Forward", "Reverse", "Ping-Pong", "Random", "Alternate" }, 0));
    l.add (std::make_unique<AudioParameterChoice> (pid3 (id::seq ("transition")), "Seq Transition", StringArray { "Step", "Glide", "Smooth" }, 0));
    addPercent ("time", "Transition Time", 0.5f);
    addPercent ("swing", "Swing", 0.0f);
    addPercent ("gate", "Gate", 1.0f);
    addPercent ("probability", "Probability", 1.0f);
    addPercent ("humanize", "Humanize", 0.0f);
    addPercent ("morph", "A/B Pattern Morph", 0.0f);
    addPercent ("evolve", "Evolve", 0.0f);
    addPercent ("amount", "Amount", 1.0f);
    for (int i = 0; i < fa::dsp::kNumSeqLanes; ++i)
    {
        const String n = "Seq " + laneNames()[i];
        addSwitch (id::seqLane (i, "on"), n + " On", i == 0);
        l.add (std::make_unique<AudioParameterFloat> (pid3 (id::seqLane (i, "amount")), n + " Amount", NormalisableRange<float> (0.0f, 1.0f), 0.5f, pct));
    }

    // Dodato u 0.6.0 (versionHint 4): feedback, saturacija i limiter.
    const auto addFloat = [&] (const char* key, const String& name, NormalisableRange<float> range, float def, const AudioParameterFloatAttributes& text)
    {
        l.add (std::make_unique<AudioParameterFloat> (ParameterID { key, 4 }, name, range, def, text));
    };
    const NormalisableRange<float> loopRange (20.0f, 5000.0f,
        [] (float a, float b, float t) { return a * std::pow (b / a, t); },
        [] (float a, float b, float v) { return std::log (v / a) / std::log (b / a); },
        [] (float a, float b, float v) { return jlimit (a, b, v); });
    l.add (std::make_unique<AudioParameterChoice> (ParameterID { id::fbMode, 4 }, "Feedback Mode", StringArray { "Around filter", "After filter" }, 1));
    addFloat (id::fbAmount, "Feedback Amount", { -1.0f, 1.0f }, 0.0f, pct);
    addFloat (id::fbFrequency, "Feedback Frequency", loopRange, 110.0f, hz);
    addFloat (id::fbTone, "Feedback Tone", { 0.0f, 1.0f }, 0.7f, pct);
    addFloat (id::fbDrive, "Feedback Drive", { 0.0f, 36.0f }, 0.0f, db);
    addFloat (id::fbMix, "Feedback Mix", { 0.0f, 1.0f }, 1.0f, pct);
    addFloat (id::fbStereo, "Feedback Stereo", { 0.0f, 1.0f }, 0.0f, pct);
    l.add (std::make_unique<AudioParameterChoice> (ParameterID { id::satType, 4 }, "Saturation Type", saturationNames(), 0));
    addFloat (id::satDrive, "Saturation Drive", { 0.0f, 36.0f }, 12.0f, db);
    addFloat (id::satCharacter, "Saturation Character", { 0.0f, 1.0f }, 0.0f, pct);
    addFloat (id::satTone, "Saturation Tone", { -1.0f, 1.0f }, 0.0f, pct);
    addFloat (id::satMix, "Saturation Mix", { 0.0f, 1.0f }, 1.0f, pct);
    addFloat (id::satOutput, "Saturation Output", { -24.0f, 24.0f }, 0.0f, db);
    l.add (std::make_unique<AudioParameterBool> (ParameterID { id::limiter, 4 }, "Output Limiter", true));

    // Dodato u 0.7.0 (versionHint 5): spektralni procesor. Ukljucenje i rezolucija mijenjaju latenciju, pa nisu za automatizaciju.
    const auto v5 = [] (const char* key) { return ParameterID { key, 5 }; };
    const auto shiftText = AudioParameterFloatAttributes()
        .withStringFromValueFunction ([] (float v, int) { return (v > 0 ? "+" : "") + String (v, std::abs (v) < 100 ? 1 : 0) + " Hz"; });
    const NormalisableRange<float> positionRange (40.0f, 16000.0f,
        [] (float a, float b, float t) { return a * std::pow (b / a, t); },
        [] (float a, float b, float v) { return std::log (v / a) / std::log (b / a); },
        [] (float a, float b, float v) { return jlimit (a, b, v); });
    l.add (std::make_unique<AudioParameterBool> (v5 (id::specOn), "Spectral On", false, AudioParameterBoolAttributes().withAutomatable (false)));
    l.add (std::make_unique<AudioParameterChoice> (v5 (id::specSize), "Spectral Resolution", StringArray { "Fast (21 ms)", "Normal (43 ms)", "Fine (85 ms)" }, 1, fixed));
    l.add (std::make_unique<AudioParameterChoice> (v5 (id::specSource), "Spectral Input", StringArray { "After filter", "Parallel" }, 0));
    l.add (std::make_unique<AudioParameterBool> (v5 (id::specFreeze), "Spectral Freeze", false));
    l.add (std::make_unique<AudioParameterFloat> (v5 (id::specPosition), "Spectral Position", positionRange, 1000.0f, hz));
    l.add (std::make_unique<AudioParameterFloat> (v5 (id::specFocus), "Spectral Focus", NormalisableRange<float> (0.0f, 1.0f), 0.0f, pct));
    l.add (std::make_unique<AudioParameterFloat> (v5 (id::specResonance), "Spectral Resonance", NormalisableRange<float> (0.0f, 1.0f), 0.0f, pct));
    l.add (std::make_unique<AudioParameterFloat> (v5 (id::specShift), "Spectral Shift", NormalisableRange<float> (-2000.0f, 2000.0f, 0.0f, 0.35f, true), 0.0f, shiftText));
    l.add (std::make_unique<AudioParameterFloat> (v5 (id::specDeform), "Spectral Deform", NormalisableRange<float> (-1.0f, 1.0f), 0.0f, pct));
    l.add (std::make_unique<AudioParameterFloat> (v5 (id::specMix), "Spectral Mix", NormalisableRange<float> (0.0f, 1.0f), 1.0f, pct));

    // Dodato u 0.8.0 (versionHint 6): stereo i generativni modul. rnd_ parametri samo podesavaju dugme Randomize.
    const auto v6 = [] (const String& key) { return ParameterID { key, 6 }; };
    const NormalisableRange<float> unit (0.0f, 1.0f);
    const auto logRange = [] (float low, float high)
    {
        return NormalisableRange<float> (low, high, [] (float a, float b, float t) { return a * std::pow (b / a, t); },
            [] (float a, float b, float v) { return std::log (v / a) / std::log (b / a); },
            [] (float a, float b, float v) { return jlimit (a, b, v); });
    };
    const auto monoText = AudioParameterFloatAttributes()
        .withStringFromValueFunction ([] (float v, int) { return v < 1.0f ? String ("Off") : String (roundToInt (v)) + " Hz"; });
    const auto seconds = AudioParameterFloatAttributes()
        .withStringFromValueFunction ([] (float v, int) { return v < 100 ? String (v, 0) + " s" : String (v / 60, 1) + " min"; })
        .withValueFromStringFunction ([] (const String& t) { return t.getFloatValue() * (t.containsIgnoreCase ("m") ? 60.0f : 1.0f); });
    l.add (std::make_unique<AudioParameterChoice> (v6 (id::stMode), "Stereo Process", StringArray { "Left and right", "Mid only", "Side only" }, 0));
    l.add (std::make_unique<AudioParameterFloat> (v6 (id::stWidth), "Stereo Width", NormalisableRange<float> (0.0f, 2.0f), 1.0f, pct));
    l.add (std::make_unique<AudioParameterFloat> (v6 (id::stMono), "Mono Below", NormalisableRange<float> (0.0f, 500.0f), 0.0f, monoText));
    for (int i = 0; i < 2; ++i)
        l.add (std::make_unique<AudioParameterFloat> (v6 (id::lfo (i, "stereo")), "LFO " + String (i + 1) + " Stereo Phase", unit, 0.0f, degrees));
    l.add (std::make_unique<AudioParameterFloat> (v6 (id::genDrift), "Drift", unit, 0.0f, pct));
    l.add (std::make_unique<AudioParameterFloat> (v6 (id::genRate), "Drift Rate", logRange (0.01f, 4.0f), 0.2f, rate));
    l.add (std::make_unique<AudioParameterFloat> (v6 (id::genChance), "Drift Chance", unit, 1.0f, pct));
    l.add (std::make_unique<AudioParameterFloat> (v6 (id::genEvolve), "Sound Evolve", unit, 0.0f, pct));
    l.add (std::make_unique<AudioParameterFloat> (v6 (id::genTime), "Evolve Time", logRange (10.0f, 900.0f), 60.0f, seconds));
    l.add (std::make_unique<AudioParameterFloat> (v6 (id::genLimit), "Generative Limit", unit, 0.5f, pct));
    for (int i = 0; i < fa::dsp::kNumGenTargets; ++i)
        l.add (std::make_unique<AudioParameterBool> (v6 (id::genTarget (i)), "Drift " + genTargetNames()[i], i < 2));
    const auto still = AudioParameterBoolAttributes().withAutomatable (false);
    for (int i = 0; i < randomGroupNames().size(); ++i)
        l.add (std::make_unique<AudioParameterBool> (v6 (id::randomGroup (i)), "Randomize " + randomGroupNames()[i], i < 2, still));
    l.add (std::make_unique<AudioParameterFloat> (v6 (id::rndIntensity), "Randomize Intensity", unit, 0.6f, AudioParameterFloatAttributes (pct).withAutomatable (false)));
    l.add (std::make_unique<AudioParameterFloat> (v6 (id::rndRange), "Randomize Range", unit, 0.25f, AudioParameterFloatAttributes (pct).withAutomatable (false)));
    // Dodato u 1.0.0 (versionHint 7).
    l.add (std::make_unique<AudioParameterFloat> (ParameterID { id::keyTrack, 7 }, "Key Tracking", unit, 0.0f, pct));
    return l;
}

Reader::Reader (AudioProcessorValueTreeState& s)
{
    const auto g = [&s] (const String& n) { auto* p = s.getRawParameterValue (n); jassert (p != nullptr); return p; };
    modelA = g (id::modelA); modelB = g (id::modelB); blend = g (id::blend); cutoff = g (id::cutoff);
    resonance = g (id::resonance); drive = g (id::drive); response = g (id::response); slope = g (id::slope);
    input = g (id::input); output = g (id::output); mix = g (id::mix); quality = g (id::quality); bypass = g (id::bypass); keyTrack = g (id::keyTrack);
    routing = g (id::routing); offsetB = g (id::offsetB); responseB = g (id::responseB); lfo2Link = g (id::lfo2Link);
    for (int i = 0; i < 2; ++i)
        lfos[i] = { g (id::lfo (i, "rate")), g (id::lfo (i, "depth")), g (id::lfo (i, "glide")), g (id::lfo (i, "phase")),
                    g (id::lfo (i, "shape")), g (id::lfo (i, "sync")), g (id::lfo (i, "division")), g (id::lfo (i, "unipolar")), g (id::lfo (i, "stereo")) };
    fb = { g (id::fbMode), g (id::fbAmount), g (id::fbFrequency), g (id::fbTone), g (id::fbDrive), g (id::fbMix), g (id::fbStereo) };
    st = { g (id::satType), g (id::satDrive), g (id::satCharacter), g (id::satTone), g (id::satMix), g (id::satOutput) };
    limiter = g (id::limiter);
    stMode = g (id::stMode); stWidth = g (id::stWidth); stMono = g (id::stMono);
    gen = { g (id::genDrift), g (id::genRate), g (id::genChance), g (id::genEvolve), g (id::genTime), g (id::genLimit) };
    for (int i = 0; i < fa::dsp::kNumGenTargets; ++i) genOn[i] = g (id::genTarget (i));
    sp = { g (id::specOn), g (id::specSize), g (id::specSource), g (id::specFreeze), g (id::specPosition),
           g (id::specFocus), g (id::specResonance), g (id::specShift), g (id::specDeform), g (id::specMix) };
    const auto q = [&g] (const char* n) { return g (id::seq (n)); };
    sq = { q ("run"), q ("sync"), q ("hold"), q ("keep"), q ("steps"), q ("loop_start"), q ("loop_end"), q ("rate"), q ("division"),
           q ("swing"), q ("gate"), q ("probability"), q ("humanize"), q ("direction"), q ("transition"), q ("time"),
           q ("morph"), q ("evolve"), q ("amount") };
    for (int i = 0; i < fa::dsp::kNumSeqLanes; ++i)
    {
        laneOn[i] = g (id::seqLane (i, "on"));
        laneAmount[i] = g (id::seqLane (i, "amount"));
    }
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
    e.mix = f (mix); e.oversamplingStages = i (quality) + 1; e.bypass = f (bypass) > 0.5; e.keyTrack = f (keyTrack);
    e.routing = (fa::dsp::FilterRouting) i (routing); e.offsetB = f (offsetB); e.responseB = f (responseB);
    e.mod.lfo2Linked = f (lfo2Link) > 0.5;
    for (int n = 0; n < 2; ++n)
    {
        const auto& s = lfos[n]; auto& d = e.mod.lfo[n];
        d.rateHz = f (s.rate); d.depth = f (s.depth); d.glide = f (s.glide); d.phase = f (s.phase);
        d.shape = (fa::dsp::LfoShape) i (s.shape); d.sync = f (s.sync) > 0.5;
        d.division = i (s.division); d.unipolar = f (s.unipolar) > 0.5; d.stereo = f (s.stereo);
    }
    for (int n = 0; n < fa::dsp::kNumModSlots; ++n)
    {
        const auto& s = slots[n];
        e.mod.slots[(size_t) n] = { (fa::dsp::ModSource) i (s.source), (fa::dsp::ModDest) i (s.dest), f (s.amount), (fa::dsp::ModSource) i (s.scale) };
    }
    auto& s = e.seq;
    s.run = f (sq.run) > 0.5; s.sync = f (sq.sync) > 0.5; s.hold = f (sq.hold) > 0.5; s.keepPrevious = f (sq.keep) > 0.5;
    s.steps = i (sq.steps); s.loopStart = i (sq.loopStart) - 1; s.loopEnd = i (sq.loopEnd) - 1;
    s.rateHz = f (sq.rate); s.division = i (sq.division); s.swing = f (sq.swing); s.gate = f (sq.gate);
    s.probability = f (sq.probability); s.humanize = f (sq.humanize);
    s.direction = (fa::dsp::SeqDirection) i (sq.direction); s.transition = (fa::dsp::SeqTransition) i (sq.transition);
    s.transitionTime = f (sq.time); s.morph = f (sq.morph); s.evolve = f (sq.evolve); s.amount = f (sq.amount);
    for (int n = 0; n < fa::dsp::kNumSeqLanes; ++n)
    {
        s.laneOn[(size_t) n] = f (laneOn[n]) > 0.5;
        s.laneAmount[(size_t) n] = f (laneAmount[n]);
    }
    e.feedback = { (fa::dsp::FeedbackMode) i (fb.mode), f (fb.amount), f (fb.frequency), f (fb.tone), f (fb.drive), f (fb.mix), f (fb.stereo) };
    e.saturation = { (fa::dsp::SaturationType) i (st.type), f (st.drive), f (st.character), f (st.tone), f (st.mix), f (st.output) };
    e.limiter = f (limiter) > 0.5;
    e.stereo = { (fa::dsp::StereoMode) i (stMode), f (stWidth), f (stMono) };
    e.generative.drift = f (gen.drift); e.generative.rateHz = f (gen.rate); e.generative.chance = f (gen.chance);
    e.generative.evolve = f (gen.evolve); e.generative.timeSeconds = f (gen.time); e.generative.limit = f (gen.limit);
    for (int n = 0; n < fa::dsp::kNumGenTargets; ++n) e.generative.on[(size_t) n] = f (genOn[n]) > 0.5;
    e.spectral = { f (sp.on) > 0.5, (fa::dsp::SpectralSize) i (sp.size), (fa::dsp::SpectralSource) i (sp.source), f (sp.freeze) > 0.5,
                   f (sp.position), f (sp.focus), f (sp.resonance), f (sp.shift), f (sp.deform), f (sp.mix) };
    return e;
}
}
