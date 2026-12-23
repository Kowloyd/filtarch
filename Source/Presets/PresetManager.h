#pragma once
// Fabricki i korisnicki preseti. Sve se zove sa niti interfejsa.
#include <juce_audio_processors/juce_audio_processors.h>
#include "FactoryPresets.h"
#include "SequenceState.h"
#include <functional>

namespace fa::presets
{
class PresetManager
{
public:
    // Veza sa procesorom: citanje i primjena kompletnog stanja.
    struct Access
    {
        std::function<juce::ValueTree()> read;
        std::function<void (juce::ValueTree)> apply;
    };
    struct Entry
    {
        juce::String name, category;
        bool factory = true;
        int index = 0;              // fabricki
        juce::File file;            // korisnicki
    };

    PresetManager (juce::AudioProcessorValueTreeState&, fa::dsp::SequenceStore (&)[2], Access);

    static juce::File defaultFolder();
    void setFolder (const juce::File& f) { folder = f; refresh(); }
    juce::File getFolder() const { return folder; }
    void refresh();
    const std::vector<Entry>& all() const noexcept { return entries; }

    bool load (int entry);
    void loadInitial();                                   // pocetno stanje svih parametara
    void step (int direction);
    juce::Result save();                                  // samo za ucitan korisnicki preset
    juce::Result saveAs (const juce::String& name, bool overwrite);
    bool userPresetExists (const juce::String& name) const;
    juce::Result rename (const juce::String& newName);    // ucitani korisnicki preset
    juce::Result remove();                                // u korpu za otpatke
    juce::Result import (const juce::File&);
    juce::Result exportTo (const juce::File&);

    juce::String currentName() const { return name; }
    bool currentIsUser() const { return ! factory && currentFile.existsAsFile(); }
    bool isModified() const;

    // Oznaka se cuva i sa projektom.
    void writeLabel (juce::ValueTree&) const;
    void readLabel (const juce::ValueTree&);

    juce::ValueTree factoryState (int index) const;       // javno zbog testova i alata
    static bool isSessionParameter (const juce::String& id);

private:
    juce::int64 fingerprint() const;
    int currentEntry() const;
    void mark (const juce::String&, bool isFactory, const juce::File&);
    juce::File fileFor (const juce::String& presetName) const;
    juce::ValueTree defaults() const;

    juce::AudioProcessorValueTreeState& state;
    fa::dsp::SequenceStore (&sequences)[2];
    Access access;
    juce::File folder, currentFile;
    std::vector<Entry> entries;
    juce::String name { "Init" };
    bool factory = true, restoredModified = false;
    juce::int64 clean = 0;
};
}
