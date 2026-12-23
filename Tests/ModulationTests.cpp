// Testovi LFO-a, matrice i rasporeda dva filtera (bez JUCE-a).
#include "../Source/DSP/FilterEngine.h"
#include <chrono>
#include <cstdio>
#include <vector>

using namespace fa::dsp;
static int failures = 0, checks = 0;
static void check (bool ok, const char* what, double v = 0) { ++checks; if (! ok) { ++failures; std::printf ("  FAIL  %s (%.5g)\n", what, v); } }
static double dB (double x) { return 20 * std::log10 (std::max (x, 1e-15)); }
static double tone (const std::vector<float>& y, size_t from, double f, double sr)
{
    double c = 0, s = 0, W = 0; const size_t n = y.size() - from;
    for (size_t i = 0; i < n; ++i)
    { const double w = 0.5 - 0.5 * std::cos (2 * kPi * i / n); c += w * y[from + i] * std::cos (2 * kPi * f * i / sr); s += w * y[from + i] * std::sin (2 * kPi * f * i / sr); W += w; }
    return 2 * std::sqrt (c * c + s * s) / W;
}
static std::vector<float> render (const EngineParams& e, std::vector<float> L, int block = 256, double sr = 48000)
{
    FilterEngine eng; eng.prepare (sr, e); std::vector<float> R = L;
    for (size_t i = 0; i < L.size(); i += (size_t) block)
    { const int n = (int) std::min ((size_t) block, L.size() - i); eng.setParams (e); float* ch[2] { L.data() + i, R.data() + i }; eng.process (ch, 2, n); }
    check (L == R, "L i R isti"); return L;
}
static std::vector<float> sine (double f, double a, size_t n, double sr = 48000) { std::vector<float> v (n); for (size_t i = 0; i < n; ++i) v[i] = (float) (a * std::sin (2 * kPi * f * i / sr)); return v; }
static const char* shapeNames[] { "Sine", "Triangle", "Saw Up", "Saw Down", "Square", "Random", "S&H", "Complex" };

int main()
{
    std::puts ("[1] Oblici: opseg, periodicnost i najveci skok (2 Hz, 48 kHz)");
    for (int s = 0; s < kNumLfoShapes; ++s) for (double gl : { 0.0, 0.5, 1.0 })
    {
        LfoParams p; p.rateHz = 2; p.shape = (LfoShape) s; p.glide = gl; Lfo l (1); l.prepare (48000, p);
        double lo = 9, hi = -9, step = 0, prev = 0; for (int i = 0; i < 480000; ++i) { const double v = l.next (0, 0); lo = std::min (lo, v); hi = std::max (hi, v); if (i) step = std::max (step, std::abs (v - prev)); prev = v; }
        if (gl < 1) std::printf ("  %-9s glide %3.0f %%  [%5.2f, %5.2f]  skok %.5f\n", shapeNames[s], gl * 100, lo, hi, step);
        check (lo >= -1.0001 && hi <= 1.0001, "opseg", hi); check (hi > 0.6 && lo < -0.6, "puna amplituda", hi);
        if (gl > 0) check (step < 0.002, "glide uklanja skokove", step);
    }
    { LfoParams p; p.shape = LfoShape::Square; p.unipolar = true; Lfo l (1); l.prepare (48000, p); double lo = 9; for (int i = 0; i < 96000; ++i) lo = std::min (lo, l.next (0, 0)); check (lo >= 0, "unipolarno", lo); }

    std::puts ("[2] Tacnost brzine");
    for (double hz : { 0.01, 0.5, 20.0, 440.0, 4000.0 })
    {
        LfoParams p; p.rateHz = hz; Lfo l (1); l.prepare (48000, p); const int N = hz < 0.1 ? 48000 * 400 : 48000 * 20; double prev = 0, first = -1, last = 0; int c = 0;
        for (int i = 0; i < N; ++i) { const double v = l.next (0, 0); if (i && prev < 0 && v >= 0) { const double t = i - v / (v - prev); if (first < 0) first = t; else ++c; last = t; } prev = v; }
        const double f = c * 48000.0 / (last - first); check (std::abs (f / hz - 1) < 1e-4, "frekvencija", f);
    }

    std::puts ("[3] Sinhronizacija: tempo, skok, loop i zaustavljanje");
    {
        LfoParams p; p.sync = true; p.division = 8; p.shape = LfoShape::SawUp; Lfo l (1); l.prepare (48000, p);
        double ppq = 0, bpm = 120, worst = 0, step = 0, prev = 0; bool have = false;
        for (int b = 0; b < 3000; ++b)
        {
            if (b == 500) bpm = 93.7; if (b == 900) ppq = 37.25; if (b > 1200 && ppq >= 40) ppq -= 4; if (b == 2000) bpm = 180;
            l.beginBlock ({ true, bpm, ppq });
            for (int i = 0; i < 128; ++i)
            {
                const double v = l.next (0, 0), pos = ppq + i * bpm / 60 / 48000, x = pos - std::floor (pos);
                if (i == 127) worst = std::max (worst, std::abs (l.phaseNow() - x) > 0.5 ? 0 : std::abs (l.phaseNow() - x));
                if (have) step = std::max (step, std::abs (v - prev)); prev = v; have = true;
            }
            ppq += 128 * bpm / 60 / 48000;
        }
        std::printf ("  najveca greska faze %.2e ciklusa\n", worst); check (worst < 1e-6, "zakljucan na takt", worst);
        double a = 0; for (int i = 0; i < 100; ++i) { l.beginBlock ({ false, 120, ppq }); for (int k = 0; k < 480; ++k) a = std::max (a, l.next (0, 0)); } check (a > 0.9, "radi i kad je transport zaustavljen", a);
    }
    {   // skok u polovini ciklusa ne smije dati skok vrijednosti
        LfoParams p; p.sync = true; p.division = 3; Lfo l (1); l.prepare (48000, p); l.beginBlock ({ true, 120, 1.0 }); double v = 0; for (int i = 0; i < 64; ++i) v = l.next (0, 0);
        l.beginBlock ({ true, 120, 3.0 }); const double w = l.next (0, 0); check (std::abs (w - v) < 0.01, "skok pozicije bez klika", w - v); for (int i = 0; i < 4800; ++i) v = l.next (0, 0); check (v < -0.95, "nova pozicija dostignuta", v);
    }
    {   // S&H je odredjen pozicijom: isti takt, ista vrijednost
        LfoParams p; p.sync = true; p.shape = LfoShape::SampleHold; Lfo a (7), b (7); a.prepare (48000, p); b.prepare (48000, p); a.beginBlock ({ true, 120, 0 }); b.beginBlock ({ true, 120, 5.5 }); double x = 0, y = 0;
        for (int i = 0; i < 132000; ++i) x = a.next (0, 0); for (int i = 0; i < 12000; ++i) { x = a.next (0, 0); y = b.next (0, 0); } check (std::abs (x - y) < 1e-9, "ponovljiv S&H", x - y);
    }

    std::puts ("[4] Matrica");
    {
        ModulationParams p; p.lfo[0].shape = LfoShape::Square; p.lfo[0].rateHz = 1; p.slots[0] = { ModSource::Lfo1, ModDest::Cutoff, 0.5, ModSource::None }; p.slots[1] = { ModSource::Lfo1, ModDest::Resonance, -1.0, ModSource::None };
        p.slots[2] = { ModSource::Lfo1, ModDest::Drive, 1.0, ModSource::Lfo2 }; p.lfo[1].depth = 0;
        ModulationEngine m; m.prepare (48000, p); m.beginBlock ({}); for (int i = 0; i < 9600; ++i) m.next();
        check (std::abs (m.sum (ModDest::Cutoff) - 2.5) < 1e-6, "cutoff 50 % = 2.5 oktave", m.sum (ModDest::Cutoff)); check (std::abs (m.sum (ModDest::Resonance) + 1) < 1e-6, "negativna kolicina", m.sum (ModDest::Resonance));
        check (std::abs (m.sum (ModDest::Drive) - 12) < 1e-6, "skaliranje drugim izvorom", m.sum (ModDest::Drive));
        p.slots[0].dest = ModDest::Response; m.setParams (p); m.beginBlock ({}); double prev = m.sum (ModDest::Cutoff), step = 0; for (int i = 0; i < 9600; ++i) { m.next(); step = std::max (step, std::abs (m.sum (ModDest::Cutoff) - prev)); prev = m.sum (ModDest::Cutoff); }
        check (step < 0.02, "promjena odredista bez skoka", step); check (std::abs (m.sum (ModDest::Response) - 1.5) < 1e-3 && std::abs (prev) < 1e-9, "novo odrediste", m.sum (ModDest::Response));
        p.lfo2Linked = true; p.lfo[1] = p.lfo[0]; p.lfo[1].phase = 0.5; p.lfo[1].rateHz = 77; m.prepare (48000, p); m.beginBlock ({}); double worst = 0; for (int i = 0; i < 96000; ++i) { m.next(); if (i % 24000 > 100) worst = std::max (worst, std::abs (m.value (ModSource::Lfo1) + m.value (ModSource::Lfo2))); } check (worst < 1e-6, "vezani LFO 2 sa pomakom faze", worst);
    }

    std::puts ("[5] Modulacija u zvuku");
    for (int mdl = 0; mdl < kNumModels; ++mdl)
    {
        EngineParams e; e.modelA = (FilterModel) mdl; e.resonance = 0; const auto in = sine (1000, 0.1, 96000); const auto ref = render (e, in);
        auto z = e; z.mod.slots[0] = { ModSource::Lfo1, ModDest::Cutoff, 0, ModSource::None }; check (render (z, in) == ref, "kolicina 0 ne mijenja zvuk");
        z.mod.slots[0].amount = 0.6; z.mod.lfo[0].rateHz = 4; const auto w = render (z, in); double lo = 9, hi = 0; for (size_t i = 24000; i + 480 < w.size(); i += 480) { double r = 0; for (size_t k = 0; k < 480; ++k) r += w[i + k] * w[i + k]; r = std::sqrt (r / 480); lo = std::min (lo, r); hi = std::max (hi, r); }
        check (dB (hi / lo) > 12, "cutoff se cujno krece", dB (hi / lo));
        const auto w1 = render (z, in, 1), w2 = render (z, in, 1024); check (w == w1 && w == w2, "velicina bloka ne mijenja modulaciju");
    }

    std::puts ("[6] Audio-rate stabilnost: sva odredista, svi modeli, pune kolicine");
    double worst = 0;
    for (int mdl = 0; mdl < kNumModels; ++mdl) for (int d = 1; d < kNumModDests; ++d) for (double sr : { 44100.0, 192000.0 })
    {
        EngineParams e; e.modelA = (FilterModel) mdl; e.modelB = (FilterModel) ((mdl + 3) % kNumModels); e.blend = 0.5; e.resonance = 1; e.driveDb = 18; e.routing = d & 1 ? FilterRouting::Serial : FilterRouting::Parallel;
        e.mod.lfo[0].rateHz = 1700; e.mod.lfo[0].shape = d & 1 ? LfoShape::Square : LfoShape::SawUp; e.mod.lfo[1].rateHz = 311; e.mod.slots[0] = { ModSource::Lfo1, (ModDest) d, 1, ModSource::None }; e.mod.slots[1] = { ModSource::Lfo2, ModDest::Cutoff, 0.7, ModSource::None };
        const auto y = render (e, sine (110, 0.9, 6000, sr), 128, sr); double pk = 0; bool bad = false; for (float v : y) { bad |= ! std::isfinite (v); pk = std::max (pk, (double) std::abs (v)); } check (! bad && pk < 100, "stabilno", pk); worst = std::max (worst, pk); if (pk > 30) std::printf ("  glasno: model %d/%d odrediste %d sr %.0f vrh %.1f dBFS\n", mdl, (mdl + 3) % kNumModels, d, sr, dB (pk));
    }
    std::printf ("  najveci vrh %.1f dBFS\n", dB (worst));

    std::puts ("[7] Aliasing audio-rate modulacije (ton 3 kHz, LFO sinus 1 kHz na cutoff, 48 kHz)");
    {
        // Sve legalne komponente su na visekratnicima 1 kHz; nesrodan LFO otkriva preklopljene komponente.
        const double sr = 48000, fc = 3000, fm = 1009; const int kMul[] { 2, 3 };
        for (int st : kMul)
        {
            EngineParams e; e.modelA = FilterModel::MoogLadder; e.cutoffHz = 3000; e.resonance = 0.3; e.oversamplingStages = st; e.mod.lfo[0].rateHz = fm; e.mod.slots[0] = { ModSource::Lfo1, ModDest::Cutoff, 0.2, ModSource::None };
            const auto y = render (e, sine (fc, 0.25, 144000)); const double main = tone (y, 48000, fc, sr); double al = 0;
            for (int k = 22; k < 60; ++k) { double f = fc + k * fm; if (f < 24000) continue; f = 48000 - f; if (f > 0 && f < 20000) al = std::max (al, tone (y, 48000, f, sr)); }
            std::printf ("  %dx: najjaci alias %.1f dB, bocni pojas %.1f dB\n", 1 << st, dB (al / main), dB (tone (y, 48000, fc + fm, sr) / main)); check (dB (al / main) < -70, "aliasing modulacije", dB (al / main)); check (dB (tone (y, 48000, fc + fm, sr) / main) > -30, "bocni pojas postoji");
        }
    }

    std::puts ("[8] Raspored dva filtera");
    {
        const auto lvl = [] (const EngineParams& e, double f) { return dB (tone (render (e, sine (f, 0.01, 96000)), 48000, f, 48000) / 0.01); };
        EngineParams e; e.modelA = e.modelB = FilterModel::CleanDigital; e.resonance = 0; e.cutoffHz = 500; e.blend = 1; e.routing = FilterRouting::Serial;
        const double sl = lvl (e, 1500) - lvl (e, 3000); std::printf ("  serijski 24 + 24: %.1f dB/okt\n", sl); check (std::abs (sl - 48) < 1.5, "serijski nagib", sl);
        e.cutoffHz = 2000; e.offsetB = -36; e.responseB = 2; const double mid = lvl (e, 700), lo = lvl (e, 60), hi = lvl (e, 8000); std::printf ("  LP + HP pojas: 60 Hz %.1f, 700 Hz %.1f, 8 kHz %.1f dB\n", lo, mid, hi); check (mid > -1 && lo < -40 && hi < -40, "HP + LP u seriji daje pojas", mid);
        e.routing = FilterRouting::Parallel; e.blend = 1; check (lvl (e, 8000) > -1, "paralelno sa Morph 100 % = samo B", lvl (e, 8000));
        EngineParams a; a.blend = 0; const auto in = sine (300, 0.3, 24000); auto s = a; s.routing = FilterRouting::Serial; check (render (a, in) == render (s, in), "Morph 0 % = samo A u oba rasporeda");
    }

    std::puts ("[9] CPU sa modulacijom: dva filtera, stereo, 48 kHz, 4x");
    for (double hz : { 2.0, 800.0 })
    {
        EngineParams e; e.blend = 0.5; e.modelB = FilterModel::DiodeLadder; e.resonance = 0.6; e.driveDb = 9; e.mod.lfo[0].rateHz = hz; e.mod.slots[0] = { ModSource::Lfo1, ModDest::Cutoff, 0.5, ModSource::None }; e.mod.slots[1] = { ModSource::Lfo2, ModDest::Response, 0.3, ModSource::None };
        const auto in = sine (110, 0.5, 192000); const auto t = std::chrono::steady_clock::now(); render (e, in); std::printf ("  LFO %4.0f Hz: %.1f %%\n", hz, 100 * std::chrono::duration<double> (std::chrono::steady_clock::now() - t).count() / 4);
    }
    std::printf ("\n%d provjera, %d neuspjelih\n", checks, failures);
    return failures > 0 ? 1 : 0;
}
