// Provjera procesora bez hosta: parametri, stari projekti, takt DAW-a i latencija.
#include "../Source/PluginEditor.h"
#include <iostream>
#include <map>
#include <set>
using namespace juce;
namespace id = fa::params::id;
static int failures = 0;
static void check (bool ok, const String& what) { std::cout << (ok ? "  OK    " : "  FAIL  ") << what << std::endl; failures += ! ok; }

struct Head final : AudioPlayHead
{
    double ppq = 0, bpm = 120; bool playing = true;
    Optional<PositionInfo> getPosition() const override { PositionInfo i; i.setBpm (bpm); i.setPpqPosition (ppq); i.setIsPlaying (playing); return i; }
};
static void set (FilterArchitectProcessor& p, const String& n, float v) { auto* q = p.state.getParameter (n); q->setValueNotifyingHost (q->convertTo0to1 (v)); }
static float get (FilterArchitectProcessor& p, const String& n) { return p.state.getRawParameterValue (n)->load(); }

int main()
{
    ScopedJuceInitialiser_GUI init;
    FilterArchitectProcessor p;
    std::set<String> ids; for (auto* q : p.getParameters()) ids.insert (dynamic_cast<AudioProcessorParameterWithID*> (q)->paramID);
    check (ids.size() == (size_t) p.getParameters().size(), String (p.getParameters().size()) + " parametara, svi ID-ovi jedinstveni");

    bool text = true;
    for (auto* q : p.getParameters())
        for (float v : { 0.0f, 0.31f, 1.0f })
            text = text && std::abs (q->getValueForText (q->getText (v, 64)) - q->getValueForText (q->getText (q->getValueForText (q->getText (v, 64)), 64))) < 0.02f;
    check (text, "tekst i vrijednost parametara se slazu");

    {   // Projekat snimljen u 0.3.x: nema novih parametara, a B je dijelio odziv sa A.
        ValueTree old ("FILTER_ARCHITECT"); old.setProperty ("stateVersion", 1, nullptr);
        for (auto [n, v] : { std::pair (id::response, 2.0f), std::pair (id::cutoff, 432.0f), std::pair (id::blend, 0.4f) })
        { ValueTree c ("PARAM"); c.setProperty ("id", n, nullptr); c.setProperty ("value", v, nullptr); old.appendChild (c, nullptr); }
        set (p, id::mod (3, "amount"), 0.9f); set (p, id::routing, 1);
        MemoryBlock mb; AudioProcessor::copyXmlToBinary (*old.createXml(), mb); p.setStateInformation (mb.getData(), (int) mb.getSize());
        check (approximatelyEqual (get (p, id::responseB), 2.0f), "stari projekat: B Response preuzet od A");
        check (std::abs (get (p, id::cutoff) - 432.0f) < 0.1f && get (p, id::routing) < 0.5f && std::abs (get (p, id::mod (3, "amount"))) < 1e-6f, "stari projekat: novi parametri su neutralni");
    }

    {   // Obrasci se cuvaju sa projektom i u fajlu.
        auto d = p.sequences[0].get(); d[3].value[1] = -0.625f; d[5].active = false; d[7].transition = 3; d[9].probability = 0.25f; p.sequences[1].set (d);
        MemoryBlock mb; p.getStateInformation (mb); FilterArchitectProcessor q; q.setStateInformation (mb.getData(), (int) mb.getSize()); const auto e = q.sequences[1].get();
        check (std::abs (e[3].value[1] + 0.625f) < 1e-5f && ! e[5].active && e[7].transition == 3 && std::abs (e[9].probability - 0.25f) < 1e-5f, "obrazac B sacuvan u projektu");
        const TemporaryFile tmp (".faseq"); fa::dsp::SequenceData f; check (fa::presets::savePattern (tmp.getFile(), d) && fa::presets::loadPattern (tmp.getFile(), f) && f[7].transition == 3, "obrazac u fajlu");
        tmp.getFile().replaceWithText ("nije obrazac"); check (! fa::presets::loadPattern (tmp.getFile(), f) && f[7].transition == 3, "neispravan fajl se odbija");
    }

    {   // Randomize: zakljucani i zasticeni parametri, granice, izabrane grupe i Undo.
        FilterArchitectProcessor q; q.setPlayConfigDetails (2, 2, 48000, 512); q.prepareToPlay (48000, 512);
        const auto snap = [&q] { std::map<String, float> m; for (auto* x : q.getParameters()) m[dynamic_cast<AudioProcessorParameterWithID*> (x)->paramID] = x->getValue(); return m; };
        set (q, id::cutoff, 555); q.setLocked (id::cutoff, true); set (q, id::rndIntensity, 1); set (q, id::seqLane (3, "on"), 1);
        const auto before = snap(); const auto patternBefore = q.sequences[0].get(); bool guarded = true, safe = true; float peak = 0; int moved = 0;
        for (int i = 0; i < 150; ++i)
        {
            q.randomize (true, 0); const auto now = snap();
            for (const auto& [k, v] : now) { const bool changed = std::abs (v - before.at (k)) > 1e-6f; if (changed) ++moved; guarded = guarded && (! changed || (fa::presets::isRandomizable (k) && k != String (id::cutoff))); }
            safe = safe && get (q, id::resonance) <= 0.901f && std::abs (get (q, id::fbAmount)) <= 0.801f && get (q, id::drive) <= 20.01f;
            AudioBuffer<float> a (2, 512); MidiBuffer none; for (int b = 0; b < 12; ++b) { for (int k = 0; k < 512; ++k) for (int c = 0; c < 2; ++c) a.setSample (c, k, 0.4f * std::sin (0.03f * (float) (b * 512 + k))); q.processBlock (a, none); const float m = a.getMagnitude (0, 512); peak = std::isfinite (m) ? jmax (peak, m) : 1e9f; }
        }
        check (moved > 3000 && guarded, "Randomize all mijenja samo dozvoljeno, zakljucani Cutoff miruje"); check (safe, "bezbjedne granice"); check (peak <= 1.0001f, "150 nasumicnih zvukova ostaje ispod 0 dBFS, vrh " + String (peak, 3));
        q.undoRandomize(); q.randomize (true, 0); const auto a1 = snap(); q.undoRandomize(); const auto a0 = snap(); q.undoRandomize(); const auto a2 = snap(); float d = 0, e = 0; for (const auto& [k, v] : a1) { d = jmax (d, std::abs (v - a2.at (k))); e = jmax (e, std::abs (v - a0.at (k))); } check (d < 1e-5f && e > 0.05f, "Undo i ponovni Undo");
        FilterArchitectProcessor z; set (z, id::rndIntensity, 1); set (z, id::rndRange, 0.1f); const float c0 = z.state.getParameter (id::cutoff)->getValue(); bool near = true, still = true; const float sat0 = get (z, id::satDrive); const int model = (int) get (z, id::modelA);
        for (int i = 0; i < 100; ++i) { z.state.getParameter (id::cutoff)->setValueNotifyingHost (c0); z.randomize (false, 0); near = near && std::abs (z.state.getParameter (id::cutoff)->getValue() - c0) <= 0.1001f; still = still && approximatelyEqual (get (z, id::satDrive), sat0) && (int) get (z, id::modelA) == model; } check (near && still, "Randomize selected: samo izabrane grupe, u opsegu, bez promjene modela");
        MemoryBlock mb; q.getStateInformation (mb); FilterArchitectProcessor w; w.setStateInformation (mb.getData(), (int) mb.getSize()); check (w.isLocked (id::cutoff) && ! w.isLocked (id::drive), "katanac se cuva sa projektom"); ignoreUnused (patternBefore);
    }

    Head head; p.setPlayHead (&head); p.setPlayConfigDetails (2, 2, 48000, 512);
    set (p, id::lfo (0, "sync"), 1); set (p, id::lfo (0, "division"), 8); p.prepareToPlay (48000, 512);
    AudioBuffer<float> b (2, 512); MidiBuffer m; double worst = 0;
    for (int i = 0; i < 400; ++i)
    {
        if (i == 150) head.ppq = 12.3; if (i == 250) head.bpm = 97;
        b.clear(); p.processBlock (b, m); const double end = head.ppq + 511 * head.bpm / 60 / 48000;
        double d = std::abs (p.telemetry().lfoPhase[0].load() - (end - std::floor (end))); worst = jmax (worst, jmin (d, 1 - d)); head.ppq += 512 * head.bpm / 60 / 48000;
    }
    check (worst < 1e-5, "LFO prati takt hosta kroz skok i promjenu tempa, greska " + String (worst, 8));
    p.setPlayHead (nullptr); p.processBlock (b, m); check (true, "radi bez transporta");

    const int l4 = p.getLatencySamples(); set (p, id::quality, 0); check (l4 == 5 && p.getLatencySamples() == 4, "latencija prati oversampling");
    set (p, id::quality, 1); set (p, id::specOn, 1); check (p.getLatencySamples() == 2048 + 10, "latencija prati spektralni modul"); set (p, id::specSize, 2); check (p.getLatencySamples() == 4096 + 10, "latencija prati rezoluciju"); set (p, id::specOn, 0); check (p.getLatencySamples() == 5, "iskljucen modul ne dodaje latenciju");

    {   // Fabricki preseti: svaki se ucitava, zvuci bezbjedno i ne dira podesavanja projekta.
        FilterArchitectProcessor q; q.setPlayConfigDetails (2, 2, 48000, 512); q.prepareToPlay (48000, 512);
        const auto& list = fa::presets::factoryPresets(); std::set<String> names; std::map<String, int> groups; bool valid = true, applied = true, clean = true; float peak = 0, quietest = 1e9f;
        set (q, id::quality, 0); set (q, id::rndIntensity, 0.33f);
        for (int i = 0; i < (int) list.size(); ++i)
        {
            const auto& f = list[(size_t) i]; names.insert (f.name); ++groups[f.category];
            applied = applied && q.presets.load (i) && q.presets.currentName() == f.name; clean = clean && ! q.presets.isModified();
            for (const auto& pair : StringArray::fromTokens (String (f.parameters), " ", ""))
            {
                const auto n = pair.upToFirstOccurrenceOf ("=", false, false); auto* x = q.state.getParameter (n); const float v = pair.fromFirstOccurrenceOf ("=", false, false).getFloatValue();
                const bool good = x != nullptr && std::abs (get (q, n) - v) < 0.002f + std::abs (v) * 0.002f && ! fa::presets::PresetManager::isSessionParameter (n);
                if (! good) std::cout << "        " << f.name << ": " << pair << " -> " << (x ? String (get (q, n)) : String ("nepoznat")) << std::endl; valid = valid && good;
            }
            AudioBuffer<float> a (2, 512); MidiBuffer none; Random rnd (5); float level = 0;
            for (int b = 0; b < 40; ++b) { for (int k = 0; k < 512; ++k) for (int c = 0; c < 2; ++c) a.setSample (c, k, 0.3f * std::sin (0.014f * (float) (b * 512 + k)) + 0.3f * (rnd.nextFloat() - 0.5f)); q.processBlock (a, none); const float mag = a.getMagnitude (0, 512); peak = std::isfinite (mag) ? jmax (peak, mag) : 1e9f; if (b > 20) level = jmax (level, mag); }
            quietest = jmin (quietest, level);
        }
        bool even = true; for (const auto& [g, n] : groups) { ignoreUnused (g); even = even && n == 12; }
        check (list.size() == 120 && names.size() == 120 && groups.size() == 10 && even, "120 fabrickih preseta, 10 grupa po 12, sva imena razlicita");
        check (valid && applied && clean, "svaka vrijednost iz preseta je stigla do parametra");
        check (peak <= 1.0001f && quietest > 0.01f, "preseti ne prelaze 0 dBFS i nisu tihi, vrh " + String (peak, 3) + ", najtisi " + String (quietest, 3));
        check (get (q, id::quality) < 0.5f && std::abs (get (q, id::rndIntensity) - 0.33f) < 0.01f, "preseti ne mijenjaju kvalitet, limiter i Randomize");
        q.presets.load (0); q.presets.step (-1); check (q.presets.currentName() != list[0].name, "prethodni preset ide u krug"); q.presets.step (1); check (q.presets.currentName() == list[0].name, "sljedeci preset se vraca na pocetak");
    }

    {   // Korisnicki preseti u privremenom folderu.
        const auto dir = File::getSpecialLocation (File::tempDirectory).getNonexistentChildFile ("fa-presets", ""); FilterArchitectProcessor q; auto& u = q.presets; u.setFolder (dir);
        u.load (3); check (u.save().failed() && u.rename ("x").failed() && u.remove().failed(), "fabricki preset je zasticen");
        set (q, id::cutoff, 777); check (u.isModified(), "izmjena je oznacena"); auto d = q.sequences[1].get(); d[2].value[0] = 0.5f; q.sequences[1].set (d);
        check (u.saveAs ("Moj zvuk", false).wasOk() && u.currentIsUser() && ! u.isModified(), "Save As"); check (u.saveAs ("Moj zvuk", false).failed() && u.saveAs ("  ", false).failed(), "postojece ime i prazno ime se odbijaju");
        set (q, id::cutoff, 888); check (u.save().wasOk() && ! u.isModified(), "Save"); q.setLocked (id::drive, true); set (q, id::limiter, 0);
        u.loadInitial(); check (std::abs (get (q, id::cutoff) - 888) > 50, "Init"); u.load ((int) u.all().size() - 1);
        check (std::abs (get (q, id::cutoff) - 888) < 0.5f && std::abs (q.sequences[1].get()[2].value[0] - 0.5f) < 1e-5f && get (q, id::limiter) < 0.5f && q.isLocked (id::drive), "ucitavanje vraca zvuk i obrasce, a katanac i limiter ostaju");
        MemoryBlock mb; set (q, id::cutoff, 900); q.classicView = true; q.getStateInformation (mb); FilterArchitectProcessor w; w.presets.setFolder (dir); w.setStateInformation (mb.getData(), (int) mb.getSize()); check (w.presets.currentName() == "Moj zvuk" && w.presets.currentIsUser() && w.presets.isModified() && w.classicView && std::abs (get (w, id::cutoff) - 900) < 0.5f, "projekat pamti ime preseta, izmjenu i prikaz");
        check (u.rename ("Drugo ime").wasOk() && u.currentName() == "Drugo ime" && ! dir.getChildFile ("Moj zvuk.fapreset").exists(), "Rename");
        const auto out = dir.getSiblingFile (dir.getFileName() + "-izvoz.fapreset"); check (u.exportTo (out).wasOk() && u.import (out).wasOk() && u.currentName() == out.getFileNameWithoutExtension() && std::abs (get (q, id::cutoff) - 900) < 0.5f, "Export i Import");
       #if JUCE_LINUX
        File ("~/.local/share/Trash/files").createDirectory();   // server bez radne povrsine nema korpu
       #endif
        const auto doomed = dir.getChildFile (u.currentName() + ".fapreset"); check (doomed.existsAsFile() && u.remove().wasOk() && ! doomed.exists() && ! u.currentIsUser(), "Delete");
        out.replaceWithText ("nije preset"); const auto count = u.all().size(); check (u.import (out).failed() && u.all().size() == count, "neispravan fajl se odbija"); out.deleteFile(); dir.deleteRecursively();
    }

    {   // MIDI: note za Key Tracking i MIDI Learn.
        FilterArchitectProcessor q; q.setPlayConfigDetails (2, 2, 48000, 512); q.prepareToPlay (48000, 512); AudioBuffer<float> a (2, 512);
        const auto send = [&] (const MidiMessage& msg) { MidiBuffer mm; mm.addEvent (msg, 0); a.clear(); q.processBlock (a, mm); };
        const auto level = [&] (int noteNumber) { set (q, id::cutoff, 500); set (q, id::keyTrack, 1); send (MidiMessage::noteOn (1, noteNumber, 0.8f)); float r = 0; MidiBuffer none; for (int b = 0; b < 60; ++b) { for (int k = 0; k < 512; ++k) for (int c = 0; c < 2; ++c) a.setSample (c, k, 0.2f * (float) std::sin (MathConstants<double>::twoPi * 1000 * (b * 512 + k) / 48000)); q.processBlock (a, none); r = a.getRMSLevel (0, 0, 512); } return Decibels::gainToDecibels (r); };
        const float up = level (84), mid = level (60); check (up - mid > 15, "Key Tracking: dvije oktave vise otvara filter za " + String (up - mid, 1) + " dB");
        q.learnMidi (id::resonance); send (MidiMessage::controllerEvent (1, 123, 0)); q.pollMidiControllers(); check (q.learningParameter().isNotEmpty(), "sistemska MIDI poruka ne zavrsava ucenje");
        send (MidiMessage::controllerEvent (1, 74, 127)); q.pollMidiControllers(); check (q.midiControllerFor (id::resonance) == 74 && q.state.getParameter (id::resonance)->getValue() > 0.999f, "MIDI Learn veze kontroler");
        q.presets.load (0); check (q.midiControllerFor (id::resonance) == 74, "preset ne brise MIDI veze"); MemoryBlock mb; q.getStateInformation (mb); FilterArchitectProcessor w; w.setStateInformation (mb.getData(), (int) mb.getSize()); check (w.midiControllerFor (id::resonance) == 74, "MIDI veza se cuva sa projektom");
        q.forgetMidi (id::resonance); check (q.midiControllerFor (id::resonance) == -1, "MIDI veza se brise");
    }

    {   // Editor: sve stranice i oba prikaza bez hosta.
        FilterArchitectProcessor q; q.prepareToPlay (48000, 512); std::unique_ptr<AudioProcessorEditor> e { q.createEditor() }; auto* f = dynamic_cast<FilterArchitectEditor*> (e.get()); const int full = e->getHeight();
        f->useClassic (true); const int small = e->getHeight(); for (int i = 0; i < 5; ++i) { f->openPage (i); f->refresh(); } f->useClassic (false); check (small < full && e->getHeight() == full, "Classic prikaz mijenja samo velicinu i vraca se");
    }

    std::cout << failures << " neuspjelih" << std::endl; return failures ? 1 : 0;
}
