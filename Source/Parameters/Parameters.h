#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include "../DSP/FilterEngine.h"

namespace fa::params
{
// Stabilni ID-ovi. Ne mijenjati i ne brisati; novi parametri dobijaju veci versionHint.
namespace id
{
inline constexpr auto modelA = "filter_model_a", modelB = "filter_model_b", blend = "filter_blend",
    cutoff = "filter_cutoff", resonance = "filter_resonance", drive = "filter_drive",
    response = "filter_response", slope = "filter_slope", input = "input_gain", output = "output_gain",
    routing = "filter_routing", offsetB = "filter_b_offset", responseB = "filter_b_response",
    lfo2Link = "lfo2_link",
    seqReset = "seq_reset",
    fbMode = "fb_mode", fbAmount = "fb_amount", fbFrequency = "fb_frequency", fbTone = "fb_tone",
    fbDrive = "fb_drive", fbMix = "fb_mix", fbStereo = "fb_stereo",
    satType = "sat_type", satDrive = "sat_drive", satCharacter = "sat_character", satTone = "sat_tone",
    satMix = "sat_mix", satOutput = "sat_output", limiter = "output_limiter",
    specOn = "spec_on", specSize = "spec_size", specSource = "spec_source", specFreeze = "spec_freeze",
    specPosition = "spec_position", specFocus = "spec_focus", specResonance = "spec_resonance",
    specShift = "spec_shift", specDeform = "spec_deform", specMix = "spec_mix",
    stMode = "st_mode", stWidth = "st_width", stMono = "st_mono_below",
    genDrift = "gen_drift", genRate = "gen_rate", genChance = "gen_chance", genEvolve = "gen_evolve",
    genTime = "gen_time", genLimit = "gen_limit", rndIntensity = "rnd_intensity", rndRange = "rnd_range", keyTrack = "key_track",
    mix = "mix", quality = "quality", bypass = "bypass";

// "lfo1_rate" ... "lfo2_unipolar"; "mod1_source" ... "mod8_scale"
inline juce::String lfo (int index, const char* name) { return "lfo" + juce::String (index + 1) + "_" + name; }
inline juce::String seq (const char* name)            { return juce::String ("seq_") + name; }
// "seq_cutoff_on", "seq_cutoff_amount" ...
juce::String seqLane (int lane, const char* name);
juce::String genTarget (int index);        // "gen_cutoff" ...
juce::String randomGroup (int index);      // "rnd_filter" ...
inline juce::String mod (int slot, const char* name)  { return "mod" + juce::String (slot + 1) + "_" + name; }
}

juce::AudioProcessorValueTreeState::ParameterLayout createLayout();
const juce::StringArray& modelNames();
const juce::StringArray& shapeNames();
const juce::StringArray& divisionNames();
const juce::StringArray& sourceNames();
const juce::StringArray& destNames();
const juce::StringArray& laneNames();
const juce::StringArray& saturationNames();
const juce::StringArray& genTargetNames();
const juce::StringArray& randomGroupNames();

// Kesirani pokazivaci: audio nit cita samo atomicne vrijednosti.
class Reader
{
public:
    explicit Reader (juce::AudioProcessorValueTreeState&);
    fa::dsp::EngineParams read() const noexcept;
private:
    std::atomic<float>*modelA,*modelB,*blend,*cutoff,*resonance,*drive,*response,*slope,*input,*output,*mix,*quality,*bypass,*keyTrack,
        *routing,*offsetB,*responseB,*lfo2Link;
    struct Lfo { std::atomic<float>*rate,*depth,*glide,*phase,*shape,*sync,*division,*unipolar,*stereo; } lfos[2];
    struct Seq { std::atomic<float>*run,*sync,*hold,*keep,*steps,*loopStart,*loopEnd,*rate,*division,*swing,*gate,*probability,
                                   *humanize,*direction,*transition,*time,*morph,*evolve,*amount; } sq;
    struct Fb { std::atomic<float>*mode,*amount,*frequency,*tone,*drive,*mix,*stereo; } fb;
    struct Sat { std::atomic<float>*type,*drive,*character,*tone,*mix,*output; } st;
    std::atomic<float>* limiter;
    struct Spec { std::atomic<float>*on,*size,*source,*freeze,*position,*focus,*resonance,*shift,*deform,*mix; } sp;
    std::atomic<float> *stMode, *stWidth, *stMono;
    struct Gen { std::atomic<float>*drift,*rate,*chance,*evolve,*time,*limit; } gen;
    std::atomic<float>* genOn[fa::dsp::kNumGenTargets];
    std::atomic<float> *laneOn[fa::dsp::kNumSeqLanes], *laneAmount[fa::dsp::kNumSeqLanes];
    struct Slot { std::atomic<float>*source,*dest,*amount,*scale; } slots[fa::dsp::kNumModSlots];
};
}
