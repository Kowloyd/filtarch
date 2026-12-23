#include "PresetManager.h"
#include "../Parameters/Parameters.h"
#include <algorithm>

namespace fa::presets
{
using namespace juce;
namespace id = fa::params::id;

namespace
{
constexpr auto kExtension = ".fapreset";
const Identifier kName { "presetName" }, kFactory { "presetFactory" }, kModified { "presetModified" };

fa::dsp::SequenceData patternFromText (const String& text)
{
    ValueTree t ("PATTERN");
    for (const auto& lane : StringArray::fromTokens (text, " ", ""))
    {
        const auto values = StringArray::fromTokens (lane.fromFirstOccurrenceOf ("=", false, false), ",", "");
        if (values.isEmpty()) continue;
        StringArray full;
        for (int i = 0; i < fa::dsp::kMaxSteps; ++i) full.add (values[i % values.size()]);
        t.setProperty (Identifier (lane.upToFirstOccurrenceOf ("=", false, false)), full.joinIntoString (" "), nullptr);
    }
    return patternFromTree (t);
}
}

PresetManager::PresetManager (AudioProcessorValueTreeState& s, fa::dsp::SequenceStore (&patterns)[2], Access a)
    : state (s), sequences (patterns), access (std::move (a)), folder (defaultFolder())
{
    refresh();
    clean = fingerprint();
}

File PresetManager::defaultFolder()
{
    auto base = File::getSpecialLocation (File::userApplicationDataDirectory);
   #if JUCE_MAC
    base = base.getChildFile ("Application Support");
   #endif
    return base.getChildFile ("Filter Architect").getChildFile ("Presets");
}

// Podesavanja koja pripadaju projektu i slusanju, a ne zvuku. Preseti ih ne diraju.
bool PresetManager::isSessionParameter (const String& p)
{
    return p == id::bypass || p == id::quality || p == id::limiter || p == id::seqReset || p.startsWith ("rnd_");
}

void PresetManager::refresh()
{
    entries.clear();
    const auto& f = factoryPresets();
    for (int i = 0; i < (int) f.size(); ++i) entries.push_back ({ f[(size_t) i].name, f[(size_t) i].category, true, i, {} });

    auto files = folder.findChildFiles (File::findFiles, false, String ("*") + kExtension);
    files.sort();
    for (const auto& file : files) entries.push_back ({ file.getFileNameWithoutExtension(), "User", false, 0, file });
}

ValueTree PresetManager::defaults() const
{
    ValueTree t (state.state.getType());
    for (auto* p : state.processor.getParameters())
        if (auto* r = dynamic_cast<RangedAudioParameter*> (p))
        {
            ValueTree v ("PARAM");
            v.setProperty ("id", r->paramID, nullptr);
            v.setProperty ("value", r->convertFrom0to1 (isSessionParameter (r->paramID) ? r->getValue() : r->getDefaultValue()), nullptr);
            t.appendChild (v, nullptr);
        }
    t.setProperty ("stateVersion", 7, nullptr);
    return t;
}

ValueTree PresetManager::factoryState (int index) const
{
    const auto& preset = factoryPresets()[(size_t) index];
    auto t = defaults();
    for (const auto& pair : StringArray::fromTokens (String (preset.parameters), " ", ""))
    {
        auto node = t.getChildWithProperty ("id", pair.upToFirstOccurrenceOf ("=", false, false));
        jassert (node.isValid());
        if (node.isValid()) node.setProperty ("value", pair.fromFirstOccurrenceOf ("=", false, false).getFloatValue(), nullptr);
    }
    ValueTree all ("SEQUENCES");
    all.appendChild (patternToTree (patternFromText (preset.pattern)), nullptr);
    all.appendChild (patternToTree ({}), nullptr);
    t.appendChild (all, nullptr);
    return t;
}

void PresetManager::mark (const String& newName, bool isFactory, const File& file)
{
    name = newName; factory = isFactory; currentFile = file;
    restoredModified = false;
    clean = fingerprint();
}

bool PresetManager::load (int entry)
{
    if (! isPositiveAndBelow (entry, (int) entries.size())) return false;
    const auto e = entries[(size_t) entry];
    if (e.factory) access.apply (factoryState (e.index));
    else
    {
        const auto xml = parseXML (e.file);
        if (xml == nullptr || ! xml->hasTagName (state.state.getType())) return false;
        auto t = ValueTree::fromXml (*xml);
        // Bypass, limiter i slicno ostaju kakvi jesu, kao i kod fabrickih preseta.
        for (auto node : t)
            if (const auto p = node.getProperty ("id").toString(); node.hasType ("PARAM") && isSessionParameter (p) && state.getRawParameterValue (p) != nullptr)
                node.setProperty ("value", state.getRawParameterValue (p)->load(), nullptr);
        access.apply (t);
    }
    mark (e.name, e.factory, e.file);
    return true;
}

void PresetManager::loadInitial() { access.apply (defaults()); mark ("Init", true, {}); }

int PresetManager::currentEntry() const
{
    for (int i = 0; i < (int) entries.size(); ++i)
        if (entries[(size_t) i].factory == factory && entries[(size_t) i].name == name) return i;
    return -1;
}

void PresetManager::step (int direction)
{
    if (entries.empty()) return;
    const int n = (int) entries.size(), now = currentEntry();
    load (now < 0 ? (direction > 0 ? 0 : n - 1) : (now + direction + n) % n);
}

File PresetManager::fileFor (const String& presetName) const
{
    const auto legal = File::createLegalFileName (presetName.trim());
    return legal.isEmpty() ? File() : folder.getChildFile (legal + kExtension);
}

bool PresetManager::userPresetExists (const String& presetName) const { return fileFor (presetName).existsAsFile(); }

Result PresetManager::save()
{
    if (! currentIsUser()) return Result::fail ("Factory presets are protected. Use Save As.");
    return saveAs (name, true);
}

Result PresetManager::saveAs (const String& presetName, bool overwrite)
{
    const auto file = fileFor (presetName);
    if (file == File()) return Result::fail ("Enter a name for the preset.");
    if (file.existsAsFile() && ! overwrite) return Result::fail ("A preset with this name already exists.");
    if (const auto made = folder.createDirectory(); made.failed()) return made;
    const auto xml = access.read().createXml();
    if (xml == nullptr || ! xml->writeTo (file)) return Result::fail ("The preset could not be written to disk.");
    refresh();
    mark (file.getFileNameWithoutExtension(), false, file);
    return Result::ok();
}

Result PresetManager::rename (const String& newName)
{
    if (! currentIsUser()) return Result::fail ("Factory presets cannot be renamed.");
    const auto target = fileFor (newName);
    if (target == File()) return Result::fail ("Enter a name for the preset.");
    if (target == currentFile) return Result::ok();
    if (target.existsAsFile() && target.getFullPathName().compareIgnoreCase (currentFile.getFullPathName()) != 0)
        return Result::fail ("A preset with this name already exists.");
    if (! currentFile.moveFileTo (target)) return Result::fail ("The preset could not be renamed.");
    currentFile = target; name = target.getFileNameWithoutExtension();
    refresh();
    return Result::ok();
}

Result PresetManager::remove()
{
    if (! currentIsUser()) return Result::fail ("Factory presets cannot be deleted.");
    if (! currentFile.moveToTrash()) return Result::fail ("The preset could not be moved to the bin.");
    currentFile = File();
    refresh();
    return Result::ok();
}

Result PresetManager::import (const File& source)
{
    const auto xml = parseXML (source);
    if (xml == nullptr || ! xml->hasTagName (state.state.getType())) return Result::fail ("This is not a Filter Architect preset.");
    if (const auto made = folder.createDirectory(); made.failed()) return made;
    auto target = fileFor (source.getFileNameWithoutExtension());
    if (target == File()) return Result::fail ("The file name cannot be used for a preset.");
    if (target != source)
    {
        target = target.getNonexistentSibling();
        if (! source.copyFileTo (target)) return Result::fail ("The preset could not be copied.");
    }
    refresh();
    for (int i = 0; i < (int) entries.size(); ++i)
        if (entries[(size_t) i].file == target && ! entries[(size_t) i].factory)
            return load (i) ? Result::ok() : Result::fail ("The preset could not be loaded.");
    return Result::fail ("The preset could not be found after import.");
}

Result PresetManager::exportTo (const File& target)
{
    const auto xml = access.read().createXml();
    return xml != nullptr && xml->writeTo (target.withFileExtension (kExtension)) ? Result::ok() : Result::fail ("The preset could not be written.");
}

int64 PresetManager::fingerprint() const
{
    int64 h = 1469598103934665603LL;
    const auto add = [&h] (float v) { h = (int64) (((uint64) h ^ (uint64) (int64) std::lround (v * 100000.0f)) * 1099511628211ULL); };
    for (auto* p : state.processor.getParameters())
        if (auto* r = dynamic_cast<RangedAudioParameter*> (p); r != nullptr && ! isSessionParameter (r->paramID)) add (r->getValue());
    for (const auto& s : sequences)
        for (const auto& st : s.get())
        {
            for (float v : st.value) add (v);
            add (st.probability); add (st.active ? 1.0f : 0.0f); add ((float) st.transition);
        }
    return h;
}

bool PresetManager::isModified() const { return restoredModified || fingerprint() != clean; }

void PresetManager::writeLabel (ValueTree& t) const
{
    t.setProperty (kName, name, nullptr);
    t.setProperty (kFactory, factory, nullptr);
    t.setProperty (kModified, isModified(), nullptr);
}

void PresetManager::readLabel (const ValueTree& t)
{
    const String n = t.getProperty (kName, "Init").toString();
    const bool f = (bool) t.getProperty (kFactory, true);
    mark (n, f, f ? File() : fileFor (n));
    restoredModified = (bool) t.getProperty (kModified, false);
}
}
