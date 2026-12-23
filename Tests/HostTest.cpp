// Ucitava izgradjeni VST3 kao host i provjerava zvuk, stanje, automatizaciju, layout i editor.
#include <juce_audio_processors/juce_audio_processors.h>
#include <iostream>
using namespace juce;

static int failures = 0;
static void check (bool ok, const String& what) { std::cout << (ok ? "  OK    " : "  FAIL  ") << what << std::endl; failures += ! ok; }

static AudioProcessorParameter* find (AudioPluginInstance& p, const String& name)
{
    for (auto* q : p.getParameters()) if (q->getName (64) == name) return q;
    return nullptr;
}
static AudioBuffer<float> render (AudioPluginInstance& p, double sr, int block, int total, double hz)
{
    p.setPlayConfigDetails (2, 2, sr, block); p.prepareToPlay (sr, block);
    AudioBuffer<float> out (2, total); MidiBuffer midi;
    for (int i = 0; i < total; i += block)
    {
        const int n = jmin (block, total - i); AudioBuffer<float> b (2, n);
        for (int c = 0; c < 2; ++c) for (int k = 0; k < n; ++k) b.setSample (c, k, 0.25f * (float) std::sin (MathConstants<double>::twoPi * hz * (i + k) / sr));
        p.processBlock (b, midi);
        for (int c = 0; c < 2; ++c) out.copyFrom (c, i, b, c, 0, n);
    }
    p.releaseResources(); return out;
}

int main (int argc, char** argv)
{
    if (argc < 2) return 2;
    ScopedJuceInitialiser_GUI init;
    VST3PluginFormat fmt; OwnedArray<PluginDescription> found;
    fmt.findAllTypesForFile (found, String::fromUTF8 (argv[1]));
    check (found.size() == 1, "host pronalazi plugin"); if (found.isEmpty()) return 1;
    String err; auto p = fmt.createInstanceFromDescription (*found[0], 48000, 512, err);
    check (p != nullptr, "instanca " + err); if (! p) return 1;
    for (auto* q : p->getParameters()) std::cout << "        " << q->getName (64) << " = " << q->getCurrentValueAsText() << std::endl;

    const auto lvl = [] (const AudioBuffer<float>& b) { return Decibels::gainToDecibels (b.getRMSLevel (0, b.getNumSamples() / 2, b.getNumSamples() / 2)); };
    // Bez rezonance: ljestve pri 20 % rezonance namjerno gube oko 5 dB basa.
    find (*p, "Resonance")->setValue (0.0f);
    const float lo = lvl (render (*p, 48000, 512, 48000, 100)), hi = lvl (render (*p, 48000, 512, 48000, 8000));
    std::cout << "        100 Hz: " << lo << " dB, 8 kHz: " << hi << " dB, latencija: " << p->getLatencySamples() << std::endl;
    check (std::abs (lo + 15.05f) < 0.8f && hi < -70, "LP 24 dB propusta 100 Hz (ulaz -15.05 dB) i prigusuje 8 kHz");

    bool ok = true;
    for (double sr : { 44100.0, 48000.0, 88200.0, 96000.0, 176400.0, 192000.0 }) for (int bs : { 16, 441, 2048 })
    { const auto b = render (*p, sr, bs, 8192, 220); const float m = b.getMagnitude (0, b.getNumSamples()); ok = ok && std::isfinite (m) && m > 0.05f && m < 1.0f; }
    check (ok, "6 frekvencija uzorkovanja x 3 velicine bloka");

    find (*p, "Cutoff")->setValue (0.8f); find (*p, "Model A")->setValue (1.0f); find (*p, "Resonance")->setValue (0.73f); find (*p, "Response")->setValue (0.41f);
    render (*p, 48000, 512, 4096, 100);
    MemoryBlock st; p->getStateInformation (st); std::vector<float> saved; for (auto* q : p->getParameters()) saved.push_back (q->getValue());
    const auto refAudio = render (*p, 48000, 512, 24000, 300);
    auto p2 = fmt.createInstanceFromDescription (*found[0], 48000, 512, err);
    p2->setStateInformation (st.getData(), (int) st.getSize());
    float worst = 0; for (int i = 0; i < p2->getParameters().size(); ++i) worst = jmax (worst, std::abs (saved[(size_t) i] - p2->getParameters()[i]->getValue()));
    check (worst < 1e-5f, "stanje sesije vraceno, najveca razlika " + String (worst, 8));
    auto again = render (*p2, 48000, 512, 24000, 300); for (int c = 0; c < 2; ++c) again.addFrom (c, 0, refAudio, c, 0, 24000, -1.0f);
    check (again.getMagnitude (0, 24000) < 1e-5f, "isti zvuk nakon ucitavanja, razlika " + String (Decibels::gainToDecibels (again.getMagnitude (0, 24000)), 1) + " dB");
    const char junk[] = "nije stanje"; p2->setStateInformation (junk, sizeof (junk)); check (true, "neispravno stanje ne rusi plugin");

    p2->enableAllBuses(); auto mono = p2->getBusesLayout(); mono.inputBuses.set (0, AudioChannelSet::mono()); mono.outputBuses.set (0, AudioChannelSet::mono());
    check (p2->setBusesLayout (mono), "mono layout");

    if (std::unique_ptr<AudioProcessorEditor> ed { p->createEditorIfNeeded() }) check (ed->getWidth() >= 700, "editor " + String (ed->getWidth()) + " x " + String (ed->getHeight()));
    else check (false, "editor");
    p.reset(); p2.reset();
    std::cout << failures << " neuspjelih" << std::endl;
    return failures ? 1 : 0;
}
