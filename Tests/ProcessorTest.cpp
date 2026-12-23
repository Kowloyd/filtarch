// Provjera procesora bez hosta: parametri, stari projekti, takt DAW-a i latencija.
#include "../Source/PluginEditor.h"
#include <iostream>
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
    std::cout << failures << " neuspjelih" << std::endl; return failures ? 1 : 0;
}
