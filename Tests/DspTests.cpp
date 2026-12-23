// Samostalni testovi DSP jezgra (bez JUCE-a). Vraca broj neuspjelih provjera.
#include "../Source/DSP/FilterEngine.h"
#include <chrono>
#include <cstdio>
#include <cstring>
#include <vector>

using namespace fa::dsp;
static int failures = 0, checks = 0;
static void check (bool ok, const char* what, double val = 0)
{
    ++checks; if (! ok) { ++failures; }
    if (! ok) std::printf ("  FAIL  %s (%.4g)\n", what, val);
}
static const char* names[] { "Moog", "ARP4012", "ARP4072", "SEM", "IR3109", "MS-20", "Clean", "Diode" };
static double dB (double x) { return 20 * std::log10 (std::max (x, 1e-15)); }

static double toneGain (const std::vector<double>& y, double f, double sr)
{
    double c = 0, s = 0, W = 0; const size_t n = y.size();
    for (size_t i = 0; i < n; ++i)
    {
        const double w = 0.5 - 0.5 * std::cos (2 * kPi * i / n);
        c += w * y[i] * std::cos (2 * kPi * f * i / sr); s += w * y[i] * std::sin (2 * kPi * f * i / sr); W += w;
    }
    return 2 * std::sqrt (c * c + s * s) / W;
}
// Odziv izmjeren sinusom malog nivoa (linearni rezim).
static double magnitude (FilterModel m, double fc, double res, double resp, Slope sl, double f, double amp = 1e-3, double drive = 1)
{
    const double sr = 192000; FilterVoice v; v.setModel (m);
    FilterParams p; p.cutoffHz = fc; p.resonance = res; p.response = ResponseWeights::fromPosition (resp); p.slope = sl; p.drive = drive;
    v.setParams (p, sr);
    const int settle = 96000, N = 96000; std::vector<double> y (N);
    for (int i = 0; i < settle + N; ++i)
    { const double o = v.process (amp * std::sin (2 * kPi * f * i / sr)); if (i >= settle) y[(size_t) (i - settle)] = o; }
    // referentna faza nije bitna, trazimo samo amplitudu
    return dB (toneGain (y, f, sr) / amp);
}
static EngineParams base (int m) { EngineParams e; e.modelA = (FilterModel) m; return e; }

static void run (FilterEngine& e, std::vector<float>& L, std::vector<float>& R, int block)
{
    for (size_t i = 0; i < L.size(); i += (size_t) block)
    {
        const int n = (int) std::min ((size_t) block, L.size() - i);
        float* ch[2] { L.data() + i, R.data() + i }; e.process (ch, 2, n);
    }
}

int main (int argc, char** argv)
{
    const bool csv = argc > 1 && ! std::strcmp (argv[1], "--csv");
    if (csv)
    {
        std::printf ("model,res,freq,db\n");
        for (int m = 0; m < kNumModels; ++m) for (double r : { 0.0, 0.7 })
            for (int i = 0; i <= 60; ++i)
            { const double f = 30 * std::pow (16000.0 / 30, i / 60.0);
              std::printf ("%s,%.1f,%.1f,%.2f\n", names[m], r, f, magnitude ((FilterModel) m, 1000, r, 0, Slope::dB24, f)); }
        return 0;
    }

    std::puts ("[1] Odziv i nagibi (fc = 500 Hz)");
    for (int i = 0; i < kNumModels; ++i)
    {
        const auto m = (FilterModel) i;
        // Diodne ljestve imaju vrlo rasirene polove, pa se nagibi mjere dalje od cutoffa.
        const bool diode = m == FilterModel::DiodeLadder;
        const double fLp = diode ? 100 : 500, fHp = diode ? 5000 : 500;
        const double pass = magnitude (m, fHp, 0, 0, Slope::dB24, 40);
        const double lpS = magnitude (m, fLp, 0, 0, Slope::dB24, 4000) - magnitude (m, fLp, 0, 0, Slope::dB24, 8000);
        const double hpS = magnitude (m, fHp, 0, 2, Slope::dB24, 40) - magnitude (m, fHp, 0, 2, Slope::dB24, 20);
        const double hpPass = magnitude (m, fLp, 0, 2, Slope::dB24, 10000);
        const double bpPk = magnitude (m, 500, 0, 3, Slope::dB24, 500);
        const double notch = magnitude (m, 500, 0, 1, Slope::dB24, 500);
        std::printf ("  %-8s pass %6.2f  LP %5.1f dB/okt  HP %5.1f dB/okt  HPpass %5.2f  BPpeak %5.2f  notch %6.1f\n", names[i], pass, lpS, hpS, hpPass, bpPk, notch);
        const double eLp = m == FilterModel::KorgMs20 ? 12 : 24, eHp = m == FilterModel::KorgMs20 ? 6 : 24;
        check (std::abs (pass) < 1, "prolazni opseg LP", pass); check (std::abs (lpS - eLp) < 1.5, "nagib LP", lpS);
        check (std::abs (hpS - eHp) < 1.5, "nagib HP", hpS); check (std::abs (hpPass) < 1, "prolazni opseg HP", hpPass);
        check (std::abs (bpPk) < 1.5, "vrh BP", bpPk); check (notch < -40, "dubina notcha", notch);
    }

    std::puts ("[2] Tisina, samooscilacija i stimovanje (48 kHz, 4x, resonance = 1, fc = 440 Hz)");
    for (int i = 0; i < kNumModels; ++i)
    {
        auto e = base (i); e.cutoffHz = 440; e.resonance = 1;
        FilterEngine eng; eng.prepare (48000, e);
        std::vector<float> L (48000 * 8, 0.0f), R = L; run (eng, L, R, 256);
        double pk = 0; int zc = 0; double first = 0, last = 0;
        for (size_t n = 48000 * 6; n < L.size(); ++n)
        {
            pk = std::max (pk, (double) std::abs (L[n]));
            if (L[n - 1] < 0 && L[n] >= 0) { const double t = n - (double) L[n] / (L[n] - L[n - 1]); if (! zc) first = t; last = t; ++zc; }
        }
        const bool osc = dB (pk) > -60; const double f = zc > 1 ? (zc - 1) * 48000.0 / (last - first) : 0;
        const double cents = osc ? 1200 * std::log2 (f / 440) : 0;
        std::printf ("  %-8s %s  vrh %7.1f dBFS  f %7.2f Hz  (%+.1f centi)\n", names[i], osc ? "oscilira   " : "ne oscilira", dB (pk), osc ? f : 0, cents);
        const bool expect = i != (int) FilterModel::OberheimSem && i != (int) FilterModel::CleanDigital;
        check (osc == expect, "samooscilacija prema modelu", dB (pk)); check (pk < 2.0, "nivo oscilacije", dB (pk));
        if (osc) check (std::abs (cents) < 60, "stimovanje", cents);

        e.resonance = 0.5; eng.prepare (48000, e); std::fill (L.begin(), L.end(), 0.0f); R = L; run (eng, L, R, 256);
        pk = 0; for (float x : L) pk = std::max (pk, (double) std::abs (x)); check (dB (pk) < -110, "tisina pri res 0.5", dB (pk));
    }

    std::puts ("[3] Stres: sve frekvencije uzorkovanja, blokovi, ekstremna automatizacija");
    double worst = 0; long nonConv = 0, total = 0;
    for (double sr : { 44100.0, 48000.0, 88200.0, 96000.0, 176400.0, 192000.0 }) for (int i = 0; i < kNumModels; ++i) for (int st = 1; st <= 3; ++st)
    {
        auto e = base (i); e.oversamplingStages = st; FilterEngine eng; eng.prepare (sr, e);
        std::uint32_t r = 99u + (unsigned) i; auto rnd = [&r] { r ^= r << 13; r ^= r >> 17; r ^= r << 5; return r / 4294967295.0; };
        bool bad = false; double pk = 0;
        for (int b = 0; b < 300; ++b)
        {
            const int n = 1 + (int) (rnd() * 127); float a[128], c[128];
            for (int k = 0; k < n; ++k) { a[k] = (float) (rnd() * 4 - 2); c[k] = rnd() > 0.5 ? 1.0f : -1.0f; }
            e.cutoffHz = 20 * std::pow (1000.0, rnd()); e.resonance = rnd() > 0.5 ? 1 : rnd(); e.driveDb = rnd() * 36; e.response = rnd() * 3;
            e.blend = rnd() > 0.7 ? rnd() : 0; e.slope = (Slope) (int) (rnd() * 3.99); if (b % 40 == 0) e.modelB = (FilterModel) (int) (rnd() * 7.99);
            eng.setParams (e); float* ch[2] { a, c }; eng.process (ch, 2, n);
            for (int k = 0; k < n; ++k) { if (! std::isfinite (a[k]) || ! std::isfinite (c[k])) bad = true; pk = std::max ({ pk, (double) std::abs (a[k]), (double) std::abs (c[k]) }); }
        }
        check (! bad, "NaN/Inf"); check (pk < 100, "granica izlaza", pk); worst = std::max (worst, pk);
    }
    std::printf ("  najveci vrh %.1f dBFS\n", dB (worst));
    for (int i = 0; i < kNumModels; ++i)   // audio-rate modulacija cutoffa, svaki uzorak nov koeficijent
    {
        long nc = 0; const int N = 200000; FilterVoice v; v.setModel ((FilterModel) i); FilterParams p; p.resonance = 1; p.drive = 10; double pk = 0;
        for (int n = 0; n < N; ++n)
        {
            p.cutoffHz = 632 * std::exp2 (5 * std::sin (2 * kPi * 700.0 * n / 192000)); v.setParams (p, 192000);
            const double y = v.process (std::sin (2 * kPi * 110.0 * n / 192000)); pk = std::max (pk, std::abs (y)); nc += ! v.lastConverged();
        }
        nonConv += nc; total += N; check (nc == 0, "Newton konvergencija", (double) nc); check (std::isfinite (pk) && pk < 100, "audio-rate stabilnost", pk);
    }
    std::printf ("  audio-rate modulacija +/-5 oktava: %ld nekonvergentnih od %ld uzoraka\n", nonConv, total);

    std::puts ("[4] Velicina bloka ne mijenja zvuk");
    for (int i = 0; i < kNumModels; ++i)
    {
        std::vector<float> ref, L, R;
        for (int bl : { 1, 64, 441, 4096 })
        {
            auto e = base (i); e.resonance = 0.8; e.driveDb = 12; FilterEngine eng; eng.prepare (48000, e); L.assign (12000, 0); 
            for (size_t n = 0; n < L.size(); ++n) L[n] = (float) (0.5 * std::sin (0.03 * (double) n)); R = L; run (eng, L, R, bl);
            if (ref.empty()) ref = L; check (ref == L, "identican izlaz"); check (L == R, "stereo podudarnost");
        }
    }

    std::puts ("[5] Klikovi: skok cutoffa, promjena modela i bypass");
    for (int i = 0; i < kNumModels; ++i)
    {
        auto e = base (i); e.cutoffHz = 5000; e.resonance = 0; FilterEngine eng; eng.prepare (48000, e); double prev[3] {}, mx = 0; int n = 0;
        for (int b = 0; b < 400; ++b)
        {
            if (b == 100) e.cutoffHz = 300; if (b == 160) e.cutoffHz = 5000; if (b == 220) e.modelA = (FilterModel) ((i + 3) % kNumModels); if (b == 300) e.bypass = true; if (b == 340) e.slope = Slope::dB12;
            eng.setParams (e); float a[64], c[64]; for (int k = 0; k < 64; ++k) a[k] = c[k] = (float) (0.5 * std::sin (2 * kPi * 100 * (n + k) / 48000)); n += 64;
            float* ch[2] { a, c }; eng.process (ch, 2, 64);
            for (float x : a) { const double d3 = std::abs (x - 3 * prev[0] + 3 * prev[1] - prev[2]); if (b > 10) mx = std::max (mx, d3); prev[2] = prev[1]; prev[1] = prev[0]; prev[0] = x; }
        }
        check (mx < 0.003, "diskontinuitet (3. razlika)", mx);
    }

    std::puts ("[6] Oversampling: prolazni opseg i najjaci alias ispod 20 kHz (ton 5 kHz, drive 18 dB)");
    for (double f : { 1000.0, 15000.0, 20000.0 })
    {
        auto e = base (6); e.mix = 0; e.limiter = false; FilterEngine eng; eng.prepare (48000, e); std::vector<float> L (48000), R; for (size_t n = 0; n < L.size(); ++n) L[n] = (float) std::sin (2 * kPi * f * n / 48000); R = L; run (eng, L, R, 512);
        std::vector<double> y (L.begin() + 9600, L.end()); const double g = dB (toneGain (y, f, 48000)); check (std::abs (g) < 0.1, "ravnost", g);
    }
    for (int s = 1; s <= 3; ++s) std::printf ("  latencija %dx: %.2f uzoraka\n", 1 << s, Oversampler::latencyFor (s));
    for (int i = 0; i < kNumModels; ++i) if (i != 6) { std::printf ("  %-8s", names[i]); double prev = 0; for (int st = 1; st <= 3; ++st)
    {
        auto e = base (i); e.cutoffHz = 20000; e.driveDb = 18; e.resonance = 0; e.oversamplingStages = st; FilterEngine eng; eng.prepare (48000, e);
        const double f0 = 5000 + 7; std::vector<float> L (57600), R; for (size_t n = 0; n < L.size(); ++n) L[n] = (float) (0.5 * std::sin (2 * kPi * f0 * n / 48000)); R = L; run (eng, L, R, 512);
        std::vector<double> y (L.begin() + 9600, L.end()); double al = 0; const double fund = toneGain (y, f0, 48000);
        for (int h = 5; h < 60; h += 2) { double f = std::fmod (f0 * h, 48000.0); if (f > 24000) f = 48000 - f; if (f < 20000) al = std::max (al, toneGain (y, f, 48000)); }
        const double rel = dB (al / fund); std::printf ("  %dx: %6.1f dB", 1 << st, rel); if (st == 2) check (rel < -60, "aliasing 4x", rel); prev = rel; } (void) prev; std::puts (""); }

    std::puts ("[7] CPU: stereo, 48 kHz, 4x, res 0.7, drive 12 dB (postotak jednog jezgra)");
    for (int i = 0; i < kNumModels; ++i)
    {
        auto e = base (i); e.resonance = 0.7; e.driveDb = 12; FilterEngine eng; eng.prepare (48000, e); std::vector<float> L (48000 * 4), R;
        for (size_t n = 0; n < L.size(); ++n) L[n] = (float) (0.4 * std::sin (0.05 * (double) n) + 0.2 * std::sin (0.31 * (double) n)); R = L;
        const auto t0 = std::chrono::steady_clock::now(); run (eng, L, R, 256); const double s = std::chrono::duration<double> (std::chrono::steady_clock::now() - t0).count();
        std::printf ("  %-8s %5.1f %%\n", names[i], 100 * s / 4);
    }
    std::printf ("\n%d provjera, %d neuspjelih\n", checks, failures);
    return failures > 0 ? 1 : 0;
}
