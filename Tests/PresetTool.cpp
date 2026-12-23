// Razvojni alat: propusta tri izvora kroz svaki fabricki preset i ispisuje mjerenja (TSV).
#include "../Source/PluginProcessor.h"
#include <iostream>
using namespace juce;
struct Head final : AudioPlayHead { double ppq = 0; Optional<PositionInfo> getPosition() const override { PositionInfo i; i.setBpm (120.0); i.setPpqPosition (ppq); i.setIsPlaying (true); return i; } };

static AudioBuffer<float> source (int kind, int n)
{
    AudioBuffer<float> b (2, n); b.clear(); Random r (11 + kind); double p1 = 0, p2 = 0, low = 0;
    for (int i = 0; i < n; ++i)
    {
        const double t = i / 48000.0, beat = std::fmod (t, 0.5); double l = 0, q = 0;
        if (kind == 0)      { static const double notes[] { 55, 55, 110, 65.4, 55, 82.4, 110, 73.4 }; p1 += notes[(int) (t / 0.25) % 8] / 48000; l = q = 0.5 * (2 * (p1 - std::floor (p1)) - 1) * std::exp (-3 * std::fmod (t, 0.25)); }
        else if (kind == 1) { const double kick = std::sin (MathConstants<double>::twoPi * (50 * beat + 8 * (1 - std::exp (-beat * 35)))) * std::exp (-beat * 9), n1 = r.nextDouble() * 2 - 1, n2 = r.nextDouble() * 2 - 1, hat = std::exp (-60 * std::fmod (t, 0.125)); const double sn = std::fmod (t, 1.0) >= 0.5 ? std::exp (-16 * beat) : 0; l = 0.7 * kick + 0.3 * sn * n1 + 0.12 * hat * n1; q = 0.7 * kick + 0.3 * sn * n1 + 0.12 * hat * n2; }
        else                { for (double f : { 220.0, 261.6, 329.6, 440.0 }) { const double a = std::fmod (t * f * 1.002, 1.0), c = std::fmod (t * f * 0.998, 1.0); l += 0.09 * (2 * a - 1); q += 0.09 * (2 * c - 1); } low = 0; ignoreUnused (p2, low); }
        b.setSample (0, i, (float) l); b.setSample (1, i, (float) q);
    }
    return b;
}
// Glasnoca sa jednostavnim K-otezanjem (visokopropusni 60 Hz i +4 dB iznad 1.5 kHz).
static double loudness (const AudioBuffer<float>& b, int from)
{
    double sum = 0; for (int c = 0; c < 2; ++c) { double hp = 0, x1 = 0, lp = 0; for (int i = 0; i < b.getNumSamples(); ++i) { const double x = b.getSample (c, i); hp = 0.9922 * (hp + x - x1); x1 = x; lp += 0.178 * (hp - lp); const double k = lp + 1.585 * (hp - lp); if (i >= from) sum += k * k; } }
    return 10 * std::log10 (sum / (2.0 * (b.getNumSamples() - from)) + 1e-12);
}
// Dugotrajna provjera: preseti se smjenjuju usred zvuka, uz automatizaciju i promjenljivu velicinu bloka.
static int soak (int minutes)
{
    FilterArchitectProcessor p; Head h; Random r (99);
    p.setPlayHead (&h);
    p.setPlayConfigDetails (2, 2, 48000, 1024);
    p.prepareToPlay (48000, 1024);
    const AudioBuffer<float> src[3] { source (0, 48000 * 8), source (1, 48000 * 8), source (2, 48000 * 8) };
    const auto& all = p.getParameters();
    const int64 total = (int64) minutes * 60 * 48000;
    int64 done = 0, nextPreset = 0; int position = 0, bad = 0, loads = 0; float peak = 0;
    AudioBuffer<float> b (2, 1024); MidiBuffer m;
    while (done < total)
    {
        if (done >= nextPreset) { p.presets.load (r.nextInt (120)); ++loads; nextPreset = done + 48000 * (3 + r.nextInt (12)); }
        if (r.nextInt (20) == 0)
            if (auto* q = all[r.nextInt (all.size())]; q->isAutomatable() && q != p.getBypassParameter() && q != p.state.getParameter ("output_limiter")) q->setValueNotifyingHost (r.nextFloat());
        const int n = jmin (1 + r.nextInt (1024), 48000 * 8 - position);
        AudioBuffer<float> v (b.getArrayOfWritePointers(), 2, n);
        const auto& s = src[(done / (48000 * 40)) % 3];
        for (int c = 0; c < 2; ++c) v.copyFrom (c, 0, s, c, position, n);
        p.processBlock (v, m);
        for (int c = 0; c < 2; ++c) for (int k = 0; k < n; ++k) { const float x = std::abs (v.getSample (c, k)); if (! std::isfinite (x)) ++bad; else peak = jmax (peak, x); }
        done += n; position = (position + n) % (48000 * 8); h.ppq += n * 2.0 / 48000;
    }
    std::cout << minutes << " min, " << loads << " ucitavanja, neispravnih uzoraka " << bad << ", vrh " << peak << std::endl;
    return bad == 0 && peak <= 1.0001f ? 0 : 1;
}

// Upotreba: PresetTool [prvi poslije_zadnjeg] [folder za sirovi mono int16 zvuk], ili PresetTool soak minuta
int main (int argc, char** argv)
{
    ScopedJuceInitialiser_GUI init;
    if (argc > 2 && String (argv[1]) == "soak") return soak (String (argv[2]).getIntValue());
    const int n = 48000 * 8, total = (int) fa::presets::factoryPresets().size();
    const int first = argc > 2 ? String (argv[1]).getIntValue() : 0, last = argc > 2 ? jmin (total, String (argv[2]).getIntValue()) : total;
    const AudioBuffer<float> src[3] { source (0, n), source (1, n), source (2, n) };
    const auto append = [] (MemoryBlock& raw, const AudioBuffer<float>& o)
    {
        for (int k = 0; k < o.getNumSamples(); ++k)
        {
            const auto v = (int16) jlimit (-32767.0f, 32767.0f, 8000.0f * (o.getSample (0, k) + o.getSample (1, k)));
            raw.append (&v, 2);
        }
    };
    const auto write = [&] (const String& name, const MemoryBlock& raw)
    {
        if (argc > 3) File::getCurrentWorkingDirectory().getChildFile (argv[3]).getChildFile (name + ".raw").replaceWithData (raw.getData(), raw.getSize());
    };
    MemoryBlock dry;
    for (const auto& s : src) append (dry, s);
    write ("dry", dry);
    for (int i = first; i < last; ++i)
    {
        std::cout << fa::presets::factoryPresets()[(size_t) i].name;
        MemoryBlock raw;
        for (const auto& s : src)
        {
            FilterArchitectProcessor p; Head h;
            p.setPlayHead (&h);
            p.setPlayConfigDetails (2, 2, 48000, 256);
            p.presets.load (i);
            p.state.getParameter ("output_limiter")->setValueNotifyingHost (0);
            p.prepareToPlay (48000, 256);
            AudioBuffer<float> o (s); MidiBuffer m;
            for (int k = 0; k + 256 <= n; k += 256)
            {
                AudioBuffer<float> v (o.getArrayOfWritePointers(), 2, k, 256);
                p.processBlock (v, m);
                h.ppq += 256 * 2.0 / 48000;
            }
            std::cout << '\t' << loudness (s, 24000) << '\t' << loudness (o, 24000) << '\t' << o.getMagnitude (0, n);
            append (raw, o);
        }
        std::cout << std::endl;
        write (String (i), raw);
    }
    return 0;
}
