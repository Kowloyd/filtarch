// Razvojni alat: crta interfejs u PNG bez hosta. Upotreba: EditorSnapshot izlaz.png [skala] [page0..4] [lock:id] [id=vrijednost ...]
#include "../Source/PluginEditor.h"
#include "../Source/DSP/PatternTools.h"
int main (int argc, char** argv)
{
    if (argc < 2) return 2;
    juce::ScopedJuceInitialiser_GUI init;
    FilterArchitectProcessor p; p.prepareToPlay (48000, 512);
    int page = 0; bool classic = false;
    p.sequences[0].set (fa::dsp::randomizePattern ({}, { true, true, true, true, true, true, true }, 7));
    for (int i = 3; i < argc; ++i)
    {
        if (const juce::String s (argv[i]); s.startsWith ("page")) { page = s.getTrailingIntValue(); continue; }
        if (const juce::String s (argv[i]); s == "classic") { classic = true; continue; }
        if (const juce::String s (argv[i]); s.startsWith ("preset:")) { for (int k = 0; k < (int) p.presets.all().size(); ++k) if (p.presets.all()[(size_t) k].name == s.substring (7)) p.presets.load (k); continue; }
        if (const juce::String s (argv[i]); s.startsWith ("lock:")) { p.setLocked (s.substring (5), true); continue; }
        const auto a = juce::StringArray::fromTokens (argv[i], "=", "");
        if (auto* q = p.state.getParameter (a[0])) q->setValueNotifyingHost (q->convertTo0to1 (a[1].getFloatValue()));
    }
    // Kratak zvuk, da prikaz modulacije ima stvarne vrijednosti.
    juce::AudioBuffer<float> b (2, 512); juce::MidiBuffer m;
    juce::Random rnd (3);
    for (int i = 0; i < 60; ++i)
    {
        for (int k = 0; k < 512; ++k) for (int c = 0; c < 2; ++c) b.setSample (c, k, 0.2f * (rnd.nextFloat() - 0.5f) + 0.2f * std::sin (0.02f * (float) (i * 512 + k)));
        p.processBlock (b, m);
    }
    std::unique_ptr<juce::AudioProcessorEditor> ed { p.createEditor() };
    auto* editor = dynamic_cast<FilterArchitectEditor*> (ed.get());
    editor->openPage (page);
    if (classic) editor->useClassic (true);
    for (int i = 0; i < 7; ++i) editor->refresh();
    const float s = argc > 2 ? juce::String (argv[2]).getFloatValue() : 1.0f;
    const auto img = ed->createComponentSnapshot (ed->getLocalBounds(), true, s);
    juce::File f = juce::File::getCurrentWorkingDirectory().getChildFile (argv[1]); f.deleteFile();
    juce::FileOutputStream os (f); return juce::PNGImageFormat().writeImageToStream (img, os) ? 0 : 1;
}
