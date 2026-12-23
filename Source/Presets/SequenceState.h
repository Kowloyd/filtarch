#pragma once
// Zapis obrazaca sekvencera u stanje plugina i u zasebne .faseq fajlove.
#include <juce_data_structures/juce_data_structures.h>
#include "../DSP/Sequencer.h"

namespace fa::presets
{
juce::ValueTree patternToTree (const fa::dsp::SequenceData&);
fa::dsp::SequenceData patternFromTree (const juce::ValueTree&);

void writeSequences (juce::ValueTree& state, const fa::dsp::SequenceStore (&stores)[2]);
void readSequences (juce::ValueTree& state, fa::dsp::SequenceStore (&stores)[2]);   // uklanja obrasce iz stabla

bool savePattern (const juce::File&, const fa::dsp::SequenceData&);
bool loadPattern (const juce::File&, fa::dsp::SequenceData&);      // false: fajl nije ispravan, podaci netaknuti
}
