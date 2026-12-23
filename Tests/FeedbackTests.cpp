// Testovi povratne petlje, saturacije i limitera (bez JUCE-a).
#include "../Source/DSP/FilterEngine.h"
#include <chrono>
#include <cstdio>
#include <vector>

using namespace fa::dsp;
static int failures = 0, checks = 0;
static void check (bool ok, const char* what, double v = 0) { ++checks; if (! ok) { ++failures; std::printf ("  FAIL  %s (%.5g)\n", what, v); } }
static double dB (double x) { return 20 * std::log10 (std::max (x, 1e-15)); }
using Buf = std::vector<float>;
static Buf sine (double f, double a, size_t n, double sr = 48000) { Buf v (n); for (size_t i = 0; i < n; ++i) v[i] = (float) (a * std::sin (2 * kPi * f * (double) i / sr)); return v; }
static double tone (const Buf& y, size_t from, double f, double sr = 48000)
{
    double c = 0, s = 0, W = 0; const size_t n = y.size() - from;
    for (size_t i = 0; i < n; ++i) { const double w = 0.5 - 0.5 * std::cos (2 * kPi * (double) i / (double) n), p = 2 * kPi * f * (double) i / sr; c += w * y[from + i] * std::cos (p); s += w * y[from + i] * std::sin (p); W += w; }
    return 2 * std::sqrt (c * c + s * s) / W;
}
struct Stereo { Buf L, R; };
static Stereo render (const EngineParams& e, const Buf& in, double sr = 48000, int block = 256)
{
    FilterEngine eng; eng.prepare (sr, e); Stereo s { in, in };
    for (size_t i = 0; i < in.size(); i += (size_t) block) { const int n = (int) std::min ((size_t) block, in.size() - i); eng.setParams (e); float* ch[2] { s.L.data() + i, s.R.data() + i }; eng.process (ch, 2, n); }
    return s;
}
static double peak (const Buf& b, size_t from = 0) { double p = 0; for (size_t i = from; i < b.size(); ++i) p = std::max (p, std::isfinite (b[i]) ? (double) std::abs (b[i]) : 1e9); return p; }
static double pitch (const Buf& y, size_t from, double sr, double expect)     // najjaca komponenta blizu ocekivane
{
    double best = 0, at = 0; for (double c = -100; c <= 100; c += 2) { const double f = expect * std::exp2 (c / 1200), m = tone (y, from, f, sr); if (m > best) { best = m; at = c; } } return at;
}
static EngineParams open() { EngineParams e; e.modelA = FilterModel::CleanDigital; e.cutoffHz = 20000; e.resonance = 0; e.slope = Slope::dB12; e.limiter = false; return e; }
static const char* types[] { "Off", "Soft", "Clip", "Tube", "Diode", "Fold" };

int main()
{
    std::puts ("[1] Visina tona petlje (After, 90 %)");
    for (double sr : { 44100.0, 96000.0 }) for (int st : { 1, 3 }) for (double f : { 55.0, 220.0, 880.0, 3000.0 })
    {
        auto e = open(); e.oversamplingStages = st; e.feedback.amount = 0.9; e.feedback.frequencyHz = f; e.feedback.tone = 0.8;
        Buf in ((size_t) sr * 2, 0.0f); in[(size_t) sr / 10] = 0.5f; e.feedback.amount = 0.9;      // impuls: rezonanca zvoni na svojoj visini
        const double c = pitch (render (e, in, sr).L, (size_t) (sr * 0.12), sr, f); check (std::abs (c) <= 8, "podesenost petlje u centima", c);
    }
    {
        auto e = open(); e.modelA = FilterModel::MoogLadder; e.cutoffHz = 12000; e.feedback.amount = 1; e.feedback.frequencyHz = 220; const auto y = render (e, Buf (48000 * 6, 0.0f)); const double c = pitch (y.L, 48000 * 4, 48000, 220);
        std::printf ("  samooscilacija iz tisine: vrh %.1f dBFS, %+.0f centi\n", dB (peak (y.L, 48000 * 4)), c); check (peak (y.L, 48000 * 4) > 0.01, "samooscilacija pri 100 %", peak (y.L)); 
        e.feedback.amount = 0.8; check (dB (peak (render (e, Buf (48000 * 4, 0.0f)).L)) < -90, "tisina pri 80 %");
    }

    std::puts ("[2] Stabilnost: svi modeli, oba nacina, ekstremna i nagla podesavanja");
    double worst = 0;
    for (int m = 0; m < kNumModels; ++m) for (int mode = 0; mode < 2; ++mode) for (double sr : { 44100.0, 192000.0 })
    {
        EngineParams e; e.limiter = false; e.modelA = (FilterModel) m; e.feedback.mode = (FeedbackMode) mode; e.oversamplingStages = 1 + m % 3; FilterEngine eng; eng.prepare (sr, e); std::uint32_t r = 5u + (unsigned) m; const auto rnd = [&r] { r ^= r << 13; r ^= r >> 17; r ^= r << 5; return (double) r / 4294967295.0; }; double pk = 0;
        for (int b = 0; b < 500; ++b)
        {
            e.feedback.amount = rnd() > 0.5 ? (rnd() > 0.5 ? 1 : -1) : rnd() * 2 - 1; e.feedback.frequencyHz = 20 * std::pow (250.0, rnd()); e.feedback.tone = rnd(); e.feedback.driveDb = rnd() * 36; e.feedback.stereo = rnd(); e.resonance = rnd(); e.cutoffHz = 20 * std::pow (1000.0, rnd()); e.driveDb = rnd() * 36; e.saturation.type = (SaturationType) (int) (rnd() * 5.99); e.saturation.driveDb = rnd() * 36; e.saturation.character = rnd();
            float a[128], c[128]; for (int k = 0; k < 128; ++k) { a[k] = (float) (rnd() * 2 - 1); c[k] = (float) (rnd() * 2 - 1); } float* ch[2] { a, c }; eng.setParams (e); eng.process (ch, 2, 128); for (float x : a) pk = std::max (pk, std::isfinite (x) ? (double) std::abs (x) : 1e9); for (float x : c) pk = std::max (pk, std::isfinite (x) ? (double) std::abs (x) : 1e9);
        }
        check (pk < 100, "granica", pk); worst = std::max (worst, pk);
    }
    std::printf ("  najveci vrh bez limitera %.1f dBFS\n", dB (worst));
    for (int mode = 0; mode < 2; ++mode) { auto e = open(); e.modelA = FilterModel::MoogLadder; e.cutoffHz = 3000; e.feedback.mode = (FeedbackMode) mode; e.feedback.amount = 1; e.feedback.driveDb = 24; e.saturation.type = SaturationType::Tube; e.saturation.character = 1; const auto y = render (e, Buf (48000 * 20, 0.4f)).L; double mean = 0; for (size_t i = 48000 * 10; i < y.size(); ++i) mean += y[i]; mean /= 48000.0 * 10; check (std::abs (mean) < 0.01, "nema nakupljanja DC", mean); check (peak (y) < 8, "dugotrajna granica", peak (y)); }

    std::puts ("[3] Stereo i iskljucena petlja");
    {
        auto e = open(); e.feedback.amount = 0.8; const auto in = sine (110, 0.2, 48000); auto s = render (e, in); check (s.L == s.R, "stereo 0 % = isti kanali"); e.feedback.stereo = 1; s = render (e, in); check (s.L != s.R, "stereo 100 % razdvaja kanale");
        e.feedback.amount = 0; auto off = open(); check (render (e, in).L == render (off, in).L, "kolicina 0 je neutralna"); e.feedback.amount = 0.8; e.feedback.mix = 0; e.feedback.stereo = 0; check (render (e, in).L == render (off, in).L, "mix 0 je neutralan");
        // Petlja se pali nakon glasnog zvuka: stari sadrzaj se ne smije cuti.
        FilterEngine eng; eng.prepare (48000, off); Buf L = sine (200, 0.9, 48000), R = L; float* c1[2] { L.data(), R.data() }; eng.process (c1, 2, 48000); Buf z (48000, 0.0f), z2 = z; float* c2[2] { z.data(), z2.data() }; eng.process (c2, 2, 48000); off.feedback.amount = 0.9; off.feedback.frequencyHz = 20; eng.setParams (off); std::fill (z.begin(), z.end(), 0.0f); z2 = z; eng.process (c2, 2, 48000); check (peak (z) < 1e-4, "ukljucivanje petlje ne pusta stari zvuk", peak (z));
    }

    std::puts ("[4] Saturacija");
    for (int t = 1; t < 6; ++t)
    {
        const auto ty = (SaturationType) t; double slope = 0; for (double x = -8; x < 8; x += 1e-3) slope = std::max (slope, std::abs (saturationCurve (ty, x + 1e-3, 0.5) - saturationCurve (ty, x, 0.5)) / 1e-3); check (slope < 2.6 && std::abs (saturationCurve (ty, 0, 0.7)) < 1e-12, "kriva je neprekidna i prolazi kroz nulu", slope);
        auto e = open(); e.saturation.type = ty; e.saturation.driveDb = 18; const auto y = render (e, sine (1000, 0.25, 96000)).L; e.saturation.character = 1; const auto z = render (e, sine (1000, 0.25, 96000)).L; e.saturation.character = 0;
        const double h1 = tone (y, 48000, 1000), h2 = tone (y, 48000, 2000), h3 = tone (y, 48000, 3000); double mean = 0; for (size_t i = 48000; i < z.size(); ++i) mean += z[i]; mean /= 48000;
        const auto w = render (e, sine (5007, 0.25, 96000)).L; const double f0 = tone (w, 48000, 5007); double al = 0; for (int h = 2; h < 80; ++h) { double f = std::fmod (5007.0 * h, 48000.0); if (f > 24000) f = 48000 - f; if (5007 * h > 24000 && f < 20000 && f > 50) al = std::max (al, tone (w, 48000, f)); }
        double rms = 0, z2 = tone (z, 48000, 2000) / std::max (1e-9, tone (z, 48000, 1000)); for (size_t i = 48000; i < y.size(); ++i) rms += y[i] * y[i]; rms = std::sqrt (rms / 48000);
        std::printf ("  %-5s nivo %+5.1f dB  H2 %6.1f  H3 %6.1f  H2 pri Character 100 %%: %6.1f  alias 4x %6.1f dB\n", types[t], dB (rms / (0.25 / std::sqrt (2.0))), dB (h2 / h1), dB (h3 / h1), dB (z2), dB (al / f0));
        check (dB (h3 / h1) > -40, "cujni harmonici", dB (h3 / h1)); check (std::abs (mean) < 1e-3, "bez DC", mean); check (dB (al / f0) < -60, "aliasing", dB (al / f0)); check (ty == SaturationType::Fold || dB (z2) > -40, "Character dodaje parne harmonike", dB (z2));
        e.saturation.mix = 0; auto o = open(); check (render (e, sine (1000, 0.25, 9600)).L == render (o, sine (1000, 0.25, 9600)).L, "mix 0 je neutralan");
    }
    {   auto e = open(); e.saturation.type = SaturationType::Soft; e.saturation.driveDb = 0; e.saturation.tone = 1; const auto g = [&] (double f) { return dB (tone (render (e, sine (f, 0.01, 96000)).L, 48000, f) / 0.01); }; const double tilt = g (10000) - g (60); check (tilt > 15 && tilt < 18.1, "Tone nagib", tilt); }

    std::puts ("[5] Limiter");
    {
        auto e = open(); e.outputDb = 24; e.limiter = true; const auto y = render (e, sine (100, 0.9, 96000)); check (peak (y.L) <= SafetyLimiter::kCeiling + 1e-6, "nikad iznad praga", dB (peak (y.L))); check (peak (y.L, 48000) > 0.95, "nivo ostaje do praga", peak (y.L, 48000));
        e.outputDb = 0; auto o = e; o.limiter = false; check (render (e, sine (100, 0.8, 48000)).L == render (o, sine (100, 0.8, 48000)).L, "ispod praga bez promjene");
    }

    std::puts ("[6] Klikovi i velicina bloka");
    for (int mode = 0; mode < 2; ++mode)
    {
        auto e = open(); e.modelA = FilterModel::RolandIr3109; e.cutoffHz = 4000; e.feedback.mode = (FeedbackMode) mode; e.feedback.amount = 0.7; e.saturation.type = SaturationType::Diode; e.mod.slots[0] = { ModSource::Lfo1, ModDest::FbFrequency, 0.3, ModSource::None }; e.mod.slots[1] = { ModSource::Lfo2, ModDest::FbAmount, 0.5, ModSource::None }; e.mod.lfo[0].rateHz = 3; const auto in = sine (90, 0.3, 48000); const auto a = render (e, in).L; check (a == render (e, in, 48000, 1).L && a == render (e, in, 48000, 2048).L, "velicina bloka");
        e = open(); FilterEngine eng; eng.prepare (48000, e); double p1 = 0, p2 = 0, p3 = 0, mx = 0; int n = 0, where = 0;
        for (int b = 0; b < 700; ++b) { if (b == 100) { e.feedback.mode = (FeedbackMode) mode; e.feedback.amount = 0.6; } if (b == 250) e.feedback.amount = 0; if (b == 350) e.saturation.type = SaturationType::Soft; if (b == 450) e.saturation.type = SaturationType::Off; if (b == 550) e.feedback.mode = (FeedbackMode) (1 - mode); eng.setParams (e); float x[64], z[64]; for (int k = 0; k < 64; ++k) x[k] = z[k] = (float) (0.3 * std::sin (2 * kPi * 100 * (n + k) / 48000)); n += 64; float* ch[2] { x, z }; eng.process (ch, 2, 64); for (float v : x) { { const double d = std::abs (v - 3 * p1 + 3 * p2 - p3); if (b > 10 && d > mx) { mx = d; where = b; } } p3 = p2; p2 = p1; p1 = v; } }
        std::printf ("  najveca 3. razlika %.4f u bloku %d\n", mx, where); check (mx < 0.004, "nema klikova", mx);
    }

    std::puts ("[7] CPU: Moog, petlja i Tube, stereo, 48 kHz, 4x");
    { EngineParams e; e.feedback.amount = 0.6; e.saturation.type = SaturationType::Tube; const auto in = sine (110, 0.4, 192000); const auto t = std::chrono::steady_clock::now(); render (e, in); std::printf ("  %.1f %%\n", 100 * std::chrono::duration<double> (std::chrono::steady_clock::now() - t).count() / 4); }
    std::printf ("\n%d provjera, %d neuspjelih\n", checks, failures); return failures > 0 ? 1 : 0;
}
