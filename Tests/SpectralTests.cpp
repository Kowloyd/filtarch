// Testovi FFT-a, spektralnog procesora i njegovog mjesta u lancu (bez JUCE-a).
#include "../Source/DSP/FilterEngine.h"
#include <algorithm>
#include <chrono>
#include <cstdio>
#include <vector>

using namespace fa::dsp;
static int failures = 0, checks = 0;
static void check (bool ok, const char* what, double v = 0) { ++checks; if (! ok) { ++failures; std::printf ("  FAIL  %s (%.5g)\n", what, v); } }
static double dB (double x) { return 20 * std::log10 (std::max (x, 1e-15)); }
using Buf = std::vector<double>;
static Buf sine (double f, double a, size_t n, double sr = 48000) { Buf v (n); for (size_t i = 0; i < n; ++i) v[i] = a * std::sin (2 * kPi * f * (double) i / sr); return v; }
static Buf noise (double a, size_t n, std::uint32_t r = 77) { Buf v (n); for (auto& x : v) { r ^= r << 13; r ^= r >> 17; r ^= r << 5; x = a * ((double) r / 2147483647.5 - 1); } return v; }
static double tone (const Buf& y, size_t from, size_t n, double f, double sr = 48000)
{
    double c = 0, s = 0, W = 0; for (size_t i = 0; i < n; ++i) { const double w = 0.5 - 0.5 * std::cos (2 * kPi * (double) i / (double) n), p = 2 * kPi * f * (double) i / sr; c += w * y[from + i] * std::cos (p); s += w * y[from + i] * std::sin (p); W += w; } return 2 * std::sqrt (c * c + s * s) / W;
}
static double rms (const Buf& y, size_t from, size_t n) { double s = 0; for (size_t i = 0; i < n; ++i) s += y[from + i] * y[from + i]; return std::sqrt (s / (double) n); }
struct Out { Buf L, R; };
template <typename Edit> static Out run (const Buf& l, const Buf& r, SpectralParams p, double sr, Edit&& edit)
{
    static SpectralProcessor s; s.prepare (sr); s.setSize (p.size); Out o { Buf (l.size()), Buf (l.size()) };
    for (size_t i = 0; i < l.size(); ++i) { edit (p, i); const double in[2] { l[i], r[i] }; double out[2]; s.process (in, out, p); o.L[i] = out[0]; o.R[i] = out[1]; } return o;
}
static Out run (const Buf& l, const Buf& r, SpectralParams p, double sr = 48000) { return run (l, r, p, sr, [] (SpectralParams&, size_t) {}); }

static std::vector<float> engine (EngineParams e, const Buf& in, int block = 256, double sr = 48000)
{
    FilterEngine g; g.prepare (sr, e); std::vector<float> L (in.begin(), in.end()), R = L;
    for (size_t i = 0; i < L.size(); i += (size_t) block) { const int n = (int) std::min ((size_t) block, L.size() - i); g.setParams (e); float* ch[2] { L.data() + i, R.data() + i }; g.process (ch, 2, n); } double d = 0; for (size_t i = 0; i < L.size(); ++i) d = std::max (d, (double) std::abs (L[i] - R[i])); check (d < 1e-5, "L i R isti", d); return L;
}
static EngineParams open() { EngineParams e; e.modelA = FilterModel::CleanDigital; e.cutoffHz = 20000; e.resonance = 0; e.slope = Slope::dB12; e.limiter = false; e.spectral.on = true; return e; }

int main()
{
    std::puts ("[1] Prolaz bez promjene: izlaz = zakasnjeli ulaz");
    for (double sr : { 44100.0, 96000.0, 192000.0 }) for (int z = 0; z < 3; ++z)
    {
        SpectralParams p; p.size = (SpectralSize) z; const int N = SpectralProcessor::sizeFor (p.size, sr); const auto a = noise (0.5, (size_t) N * 5), b = noise (0.5, (size_t) N * 5, 5); const auto o = run (a, b, p, sr); double e = 0;
        for (size_t i = (size_t) N * 2; i < a.size(); ++i) e = std::max ({ e, std::abs (o.L[i] - a[i - (size_t) N]), std::abs (o.R[i] - b[i - (size_t) N]) }); check (dB (e) < -110, "rekonstrukcija i latencija", dB (e));
    }

    std::puts ("[2] Shift");
    for (double s : { 237.5, -333.3, 3.1, 1900.0 })
    {
        SpectralParams p; p.shiftHz = s; const auto x = sine (1000, 0.5, 96000); const auto y = run (x, x, p).L; const double want = tone (y, 24000, 48000, 1000 + s), left = tone (y, 24000, 48000, 1000), image = tone (y, 24000, 48000, 1000 - s);
        std::printf ("  %+7.1f Hz: nivo %+.2f dB, ostatak na 1 kHz %.0f dB, slika %.0f dB\n", s, dB (want / 0.5), dB (left / want), dB (image / want)); check (std::abs (dB (want / 0.5)) < 0.3, "nivo", dB (want / 0.5)); if (std::abs (s) > 10) { check (dB (left / want) < -50, "cistoca", dB (left / want)); check (dB (image / want) < -50, "slika", dB (image / want)); }
    }
    { SpectralParams p; p.shiftHz = -500; const auto x = sine (200, 0.5, 48000); check (dB (rms (run (x, x, p).L, 20000, 20000)) < -50, "ispod nule se uklanja"); 
      p.shiftHz = 300; const auto w = run (x, x, p, 48000, [] (SpectralParams& q, size_t i) { if (i > 20000) q.shiftHz = 0; }).L; double e = 0; for (size_t i = 40000; i < 48000; ++i) e = std::max (e, std::abs (w[i] - x[i - 2048])); check (dB (e) < -60, "povratak na 0 Hz je opet cist prolaz", dB (e)); }

    std::puts ("[3] Freeze");
    {
        SpectralParams p; auto x = sine (440, 0.3, 240000); const auto h = sine (1330, 0.2, 240000); for (size_t i = 0; i < x.size(); ++i) x[i] = i < 48000 ? x[i] + h[i] : 0;
        const auto o = run (x, x, p, 48000, [] (SpectralParams& q, size_t i) { q.freeze = i > 40000 && i < 200000; }); const auto& y = o.L; const double live = rms (y, 20000, 15000), early = rms (y, 60000, 48000), late = rms (y, 140000, 48000);
        std::printf ("  ton: poslije %+.1f dB, nakon 3 s %+.1f dB; 440 Hz %.1f dB\n", dB (early / live), dB (late / live), dB (tone (y, 100000, 48000, 440) / 0.3)); check (std::abs (dB (early / live)) < 3, "nivo ostaje", dB (early / live)); check (std::abs (dB (late / live)) < 3, "ne gubi se", dB (late / live));
        double best = 0, at = 0; for (double f = 420; f < 460; f += 0.5) { const double m = tone (y, 100000, 48000, f); if (m > best) { best = m; at = f; } } check (std::abs (at - 440) < 6, "visina ostaje", at); check (rms (y, 215000, 20000) < 1e-4, "otpustanje vraca ziv signal (tisinu)", rms (y, 215000, 20000)); { double d = 0; for (size_t i = 0; i < o.L.size(); ++i) d = std::max (d, std::abs (o.L[i] - o.R[i])); check (d < 2e-4, "stereo slika stoji", d); }
        const auto nz = noise (0.3, 240000); const auto yn = run (nz, nz, p, 48000, [] (SpectralParams& q, size_t i) { q.freeze = i > 40000; }).L; std::printf ("  sum: %+.1f dB\n", dB (rms (yn, 100000, 96000) / rms (yn, 10000, 25000))); check (std::abs (dB (rms (yn, 100000, 96000) / rms (yn, 10000, 25000))) < 4, "sum zadrzava nivo", dB (rms (yn, 100000, 96000) / rms (yn, 10000, 25000)));
    }

    std::puts ("[4] Position, Resonance i Deform");
    {
        const auto x = noise (0.3, 240000); const auto band = [] (const Buf& y, double f) { double s = 0; for (int k = 0; k < 24; ++k) { const double t = tone (y, 20000 + (size_t) k * 8000, 8000, f * (1 + 0.004 * (k % 5 - 2))); s += t * t; } return std::sqrt (s / 24); };
        const auto ref = run (x, x, {}).L; SpectralParams p; p.focus = 1; p.positionHz = 1000; auto y = run (x, x, p).L; const double c = dB (band (y, 1000) / band (ref, 1000)), lo = dB (band (y, 200) / band (ref, 200)), hi = dB (band (y, 5000) / band (ref, 5000)); std::printf ("  Focus: 200 Hz %.1f, 1 kHz %+.1f, 5 kHz %.1f dB\n", lo, c, hi); check (c > 3 && lo < -25 && hi < -25, "istice opseg", c);
        p = {}; p.resonance = 1; p.positionHz = 500; y = run (x, x, p).L; const double on = dB (band (y, 1500) / band (ref, 1500)), off = dB (band (y, 1250) / band (ref, 1250)); std::printf ("  Resonance: harmonik %+.1f, izmedju %.1f dB\n", on, off); check (on > 3 && off < -20, "harmonijski vrhovi", on - off);
        // Deform: harmonijski ton sa naglaskom na 1 kHz; naglasak se seli, tonovi ostaju.
        Buf h (120000, 0.0); for (int k = 1; k < 60; ++k) { const double f = 100.0 * k, o = std::log2 (f / 1000) / 0.4; const auto t = sine (f, 0.1 * std::exp (-0.5 * o * o), h.size()); for (size_t i = 0; i < h.size(); ++i) h[i] += t[i]; }
        p = {}; p.deform = 1; y = run (h, h, p).L; double top = 0, at = 0; for (int k = 1; k < 60; ++k) { const double t = tone (y, 24000, 48000, 100.0 * k); if (t > top) { top = t; at = 100 * k; } } std::printf ("  Deform +100 %%: vrh sa 1000 na %.0f Hz, izmedju harmonika %.0f dB\n", at, dB (tone (y, 24000, 48000, 1950) / top)); check (at >= 1700 && at <= 2300, "obvojnica za oktavu vise", at); check (dB (tone (y, 24000, 48000, 1950) / top) < -40, "tonovi ostaju na mjestu"); check (std::abs (dB (rms (y, 24000, 48000) / rms (h, 24000, 48000))) < 8, "nivo", dB (rms (y, 24000, 48000) / rms (h, 24000, 48000)));
    }

    std::puts ("[5] U lancu: latencija, mix i raspored");
    for (int z = 0; z < 3; ++z) for (int st = 1; st <= 3; ++st)
    {
        auto e = open(); e.spectral.size = (SpectralSize) z; e.oversamplingStages = st; FilterEngine g; g.prepare (48000, e); e.mix = 0; const int lat = g.latencySamples (e); const auto x = sine (100, 0.5, 48000); const auto y = engine (e, x); double err = 0; for (size_t i = 24000; i < x.size(); ++i) err = std::max (err, std::abs (y[i] - x[i - (size_t) lat])); check (err < 0.0035, "prijavljena latencija je tacna", err);
        e.bypass = true; const auto b = engine (e, x); double be = 0; for (size_t i = 24000; i < x.size(); ++i) be = std::max (be, std::abs (b[i] - x[i - (size_t) lat])); check (be < 1e-6, "bypass ima istu latenciju", be);
    }
    for (double f : { 100.0, 3000.0, 12000.0 }) { auto e = open(); const auto x = sine (f, 0.4, 96000); const auto lvl = [&] { const auto y = engine (e, x); return dB (tone (Buf (y.begin(), y.end()), 40000, 48000, f) / 0.4); }; e.mix = 1; const double full = lvl(); e.mix = 0.5; const double mid = lvl(); e.mix = 1; e.spectral.mix = 0.5; const double sm = lvl(); check (std::abs (mid) < 1.2 && std::abs (sm - full) < 0.05, "mix ne pravi cesljasti filter", mid); }
    {
        auto e = open(); e.modelA = FilterModel::MoogLadder; e.cutoffHz = 200; e.slope = Slope::dB24; const auto x = sine (4000, 0.4, 96000); e.spectral.source = SpectralSource::Parallel; auto y = engine (e, x); check (dB (tone (Buf (y.begin(), y.end()), 40000, 48000, 4000) / 0.4) > -1, "Parallel obradjuje ulaz, ne filter"); e.spectral.source = SpectralSource::AfterFilter; y = engine (e, x); check (dB (tone (Buf (y.begin(), y.end()), 40000, 48000, 4000) / 0.4) < -60, "After filter ide iza filtera");
        e.saturation.type = SaturationType::Soft; e.saturation.driveDb = 24; e.cutoffHz = 20000; e.spectral.shiftHz = 500; const auto w = engine (e, sine (1000, 0.3, 96000)); const Buf wb (w.begin(), w.end()); check (dB (tone (wb, 40000, 48000, 4500) / tone (wb, 40000, 48000, 1500)) > -25, "saturacija je iza pomaka: harmonici od 1500 Hz");
    }

    std::puts ("[6] Klikovi, blokovi i stabilnost");
    {
        auto e = open(); e.spectral.shiftHz = 120; e.spectral.resonance = 0.5; e.mod.slots[0] = { ModSource::Lfo1, ModDest::SpecPosition, 0.5, ModSource::None }; const auto x = noise (0.3, 40000); check (engine (e, x) == engine (e, x, 1) && engine (e, x) == engine (e, x, 4096), "velicina bloka");
        e = open(); e.spectral.on = false; FilterEngine g; g.prepare (48000, e); double p1 = 0, p2 = 0, p3 = 0, mx = 0; int n = 0, where = 0;
        for (int b = 0; b < 1600; ++b) { if (b == 100) e.spectral.on = true; if (b == 400) e.spectral.size = SpectralSize::Fine; if (b == 700) e.spectral.on = false; if (b == 800) e.spectral.on = true; if (b == 1100) e.oversamplingStages = 1; if (b == 1400) e.spectral.freeze = true; g.setParams (e); float a[64], c[64]; for (int k = 0; k < 64; ++k) a[k] = c[k] = (float) (0.3 * std::sin (2 * kPi * 100 * (n + k) / 48000)); n += 64; float* ch[2] { a, c }; g.process (ch, 2, 64); for (float v : a) { const double d = std::abs (v - 3 * p1 + 3 * p2 - p3); if (b > 10 && d > mx) { mx = d; where = b; } p3 = p2; p2 = p1; p1 = v; } } std::printf ("  najveca 3. razlika %.4f (blok %d)\n", mx, where); check (mx < 0.004, "ukljucivanje bez klika", mx);
        double pk = 0; bool fin = true; std::uint32_t r = 9; const auto rnd = [&r] { r ^= r << 13; r ^= r >> 17; r ^= r << 5; return (double) r / 4294967295.0; }; for (double sr : { 44100.0, 192000.0 }) { auto q = open(); q.modelA = FilterModel::KorgMs20; FilterEngine h; h.prepare (sr, q); for (int b = 0; b < 3000; ++b) { q.spectral.positionHz = 40 * std::pow (400.0, rnd()); q.spectral.focus = rnd(); q.spectral.resonance = rnd(); q.spectral.shiftHz = rnd() * 4000 - 2000; q.spectral.deform = rnd() * 2 - 1; q.spectral.freeze = rnd() > 0.7; q.feedback.amount = rnd() * 2 - 1; q.feedback.mode = b % 900 < 450 ? FeedbackMode::AroundFilter : FeedbackMode::AfterFilter; q.resonance = rnd(); if (b % 700 == 0) q.spectral.size = (SpectralSize) (int) (rnd() * 2.99); h.setParams (q); float a[64], c[64]; for (int k = 0; k < 64; ++k) { a[k] = (float) (rnd() * 2 - 1); c[k] = (float) (rnd() * 2 - 1); } float* ch[2] { a, c }; h.process (ch, 2, 64); for (float v : a) { fin = fin && std::isfinite (v); pk = std::max (pk, (double) std::abs (v)); } } } std::printf ("  najveci vrh %.1f dBFS\n", dB (pk)); check (fin && pk < 100, "stabilno", pk);
    }

    std::puts ("[7] CPU: Moog + spektralni sve ukljuceno, stereo");
    for (double sr : { 48000.0, 192000.0 }) for (int z = 0; z < 3; ++z)
    {
        auto e = open(); e.spectral.size = (SpectralSize) z; e.spectral.shiftHz = 100; e.spectral.resonance = 0.5; e.spectral.focus = 0.5; e.spectral.deform = 0.3; e.spectral.freeze = true; FilterEngine g; g.prepare (sr, e); std::vector<float> a (64, 0.1f), c = a; std::vector<double> t; const int blocks = (int) (sr * 3 / 64);
        for (int b = 0; b < blocks; ++b) { for (auto& v : a) v = 0.1f; c = a; float* ch[2] { a.data(), c.data() }; const auto s = std::chrono::steady_clock::now(); g.process (ch, 2, 64); t.push_back (std::chrono::duration<double> (std::chrono::steady_clock::now() - s).count()); } double sum = 0; for (double v : t) sum += v; std::sort (t.begin(), t.end()); const double budget = 64 / sr; std::printf ("  %3.0f kHz, prozor %5d: prosjek %4.1f %%, 99.5 %% blokova od 64 uzorka ispod %5.1f %% budzeta\n", sr / 1000, SpectralProcessor::sizeFor ((SpectralSize) z, sr), 100 * sum / 3, 100 * t[(size_t) (t.size() * 0.995)] / budget);
    }
    std::printf ("\n%d provjera, %d neuspjelih\n", checks, failures); return failures > 0 ? 1 : 0;
}
