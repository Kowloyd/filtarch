// Testovi stereo modula, stereo LFO-a i generativnog sistema (bez JUCE-a).
#include "../Source/DSP/FilterEngine.h"
#include <chrono>
#include <cstdio>
#include <vector>

using namespace fa::dsp;
static int failures = 0, checks = 0;
static void check (bool ok, const char* what, double v = 0) { ++checks; if (! ok) { ++failures; std::printf ("  FAIL  %s (%.5g)\n", what, v); } }
static double dB (double x) { return 20 * std::log10 (std::max (x, 1e-15)); }
using Buf = std::vector<float>;
struct St { Buf L, R; };
static Buf sine (double f, double a, size_t n) { Buf v (n); for (size_t i = 0; i < n; ++i) v[i] = (float) (a * std::sin (2 * kPi * f * (double) i / 48000)); return v; }
static St render (const EngineParams& e, St s, int block = 256)
{
    FilterEngine g; g.prepare (48000, e); for (size_t i = 0; i < s.L.size(); i += (size_t) block) { const int n = (int) std::min ((size_t) block, s.L.size() - i); g.setParams (e); float* ch[2] { s.L.data() + i, s.R.data() + i }; g.process (ch, 2, n); } return s;
}
static double rms (const Buf& y, size_t from = 0) { double s = 0; for (size_t i = from; i < y.size(); ++i) s += y[i] * y[i]; return std::sqrt (s / (double) (y.size() - from)); }
static Buf mix (const Buf& a, const Buf& b, float g) { Buf o (a.size()); for (size_t i = 0; i < a.size(); ++i) o[i] = 0.5f * (a[i] + g * b[i]); return o; }
static double apart (const Buf& a, const Buf& b, size_t from = 0) { double d = 0; for (size_t i = from; i < a.size(); ++i) d = std::max (d, (double) std::abs (a[i] - b[i])); return d; }
static EngineParams open() { EngineParams e; e.modelA = FilterModel::CleanDigital; e.cutoffHz = 20000; e.resonance = 0; e.slope = Slope::dB12; e.limiter = false; return e; }

int main()
{
    std::puts ("[1] Width i mono bas");
    {
        const St in { sine (300, 0.3, 48000), sine (470, 0.2, 48000) }; auto e = open(); const auto ref = render (e, in);
        e.stereo.width = 0; auto y = render (e, in); check (apart (y.L, y.R) < 1e-7, "0 % je mono"); check (apart (mix (y.L, y.R, 1), mix (ref.L, ref.R, 1)) < 1e-6, "mono zbir ostaje isti");
        e.stereo.width = 2; y = render (e, in); check (apart (mix (y.L, y.R, 1), mix (ref.L, ref.R, 1)) < 1e-6, "mono zbir isti i pri 200 %"); check (std::abs (dB (rms (mix (y.L, y.R, -1), 9600) / rms (mix (ref.L, ref.R, -1), 9600)) - 6.02) < 0.01, "strana +6 dB");
        for (double f : { 40.0, 1000.0 }) { const auto s = sine (f, 0.3, 48000); Buf neg (s); for (auto& v : neg) v = -v; e = open(); const auto a = render (e, { s, neg }); e.stereo.monoBelowHz = 200; const auto b = render (e, { s, neg }); const double g = dB (rms (b.L, 24000) / rms (a.L, 24000)); std::printf ("  strana na %4.0f Hz uz Mono Below 200 Hz: %.1f dB\n", f, g); check (f < 100 ? g < -25 : g > -0.5, "mono bas", g); }
    }

    std::puts ("[2] Mid/Side: obradjuje se samo izabrani dio");
    for (const bool spectral : { false, true }) for (int mode = 1; mode < 3; ++mode)
    {
        const auto mid = sine (3000, 0.3, 96000), side = sine (4100, 0.2, 96000); St in { mid, mid }; for (size_t i = 0; i < mid.size(); ++i) { in.L[i] = mid[i] + side[i]; in.R[i] = mid[i] - side[i]; }
        EngineParams e; e.limiter = false; e.cutoffHz = 200; e.resonance = 0; e.stereo.mode = (StereoMode) mode; e.spectral.on = spectral; const auto y = render (e, in); const double m = dB (rms (mix (y.L, y.R, 1), 48000) / rms (mid)), s = dB (rms (mix (y.L, y.R, -1), 48000) / rms (side));
        check ((mode == 1 ? m : s) < -60 && std::abs (mode == 1 ? s : m) < 0.1, "izabrani dio filtriran, drugi netaknut", mode == 1 ? s : m);
    }

    std::puts ("[3] Stereo LFO");
    {
        LfoParams p; p.rateHz = 2; p.stereo = 0.25; Lfo l (1); l.prepare (48000, p); double err = 0; Buf L, R; for (int i = 0; i < 96000; ++i) { L.push_back ((float) l.next (0, 0)); R.push_back ((float) l.right()); } for (size_t i = 0; i + 6000 < L.size(); ++i) err = std::max (err, (double) std::abs (R[i] - L[i + 6000])); check (err < 1e-5, "desni kanal je cetvrt ciklusa ispred", err);
        EngineParams e; e.limiter = false; e.mod.slots[0] = { ModSource::Lfo1, ModDest::Cutoff, 0.5, ModSource::None }; e.mod.lfo[0].rateHz = 3; const auto s = sine (1000, 0.3, 48000); auto y = render (e, { s, s }); check (y.L == y.R, "0 stepeni: isti kanali"); const auto left = y.L; e.mod.lfo[0].stereo = 0.5; y = render (e, { s, s }); check (y.L == left, "lijevi kanal se ne mijenja"); check (apart (y.L, y.R) > 0.05, "desni kanal ima svoj pokret", apart (y.L, y.R)); check (render (e, { s, s }, 1).R == y.R, "velicina bloka");
    }

    std::puts ("[4] Drift i Evolve");
    {
        GenerativeParams p; p.drift = 1; p.rateHz = 1; p.limit = 1; GenerativeEngine g; g.setParams (p); g.prepare (48000); double lo = 0, hi = 0, step = 0, prev = 0; const auto c = (size_t) ModDest::Cutoff; g.beginBlock ({}, 0);
        for (int i = 0; i < 48000 * 120; ++i) { const double v = g.next()[c]; lo = std::min (lo, v); hi = std::max (hi, v); step = std::max (step, std::abs (v - prev)); prev = v; } std::printf ("  Drift 100 %%, Limit 100 %%: cutoff od %+.2f do %+.2f oktava\n", lo, hi); check (hi <= 2.5 && lo >= -2.5, "ostaje u granici", hi); check (hi > 1 && lo < -1, "kretanje je cujno", hi); check (step < 0.001, "kretanje je glatko", step); check (std::abs (g.next()[(size_t) ModDest::Drive]) <= 0, "iskljucen cilj miruje");
        p.limit = 0.2; g.setParams (p); for (int i = 0; i < 48000 * 60; ++i) { const double v = g.next()[c]; if (i > 48000 && std::abs (v) > 0.501) { check (false, "Limit 20 %", v); break; } }
        p.chance = 0; p.limit = 1; g.setParams (p); g.prepare (48000); double top = 0; for (int i = 0; i < 480000; ++i) top = std::max (top, std::abs (g.next()[c])); check (top < 1e-9, "Chance 0 % = mirovanje", top);
        p = {}; p.evolve = 1; p.timeSeconds = 20; p.limit = 1; g.setParams (p); g.prepare (48000); double early = 0, late = 0; for (int i = 0; i < 48000 * 200; ++i) { const double v = std::abs (g.next()[c]); if (i < 48000) early = std::max (early, v); else if (i > 48000 * 40) late = std::max (late, v); } std::printf ("  Evolve: prva sekunda %.2f, kasnije do %.2f oktava\n", early, late); check (early < 0.15 && late > 1, "razvija se postepeno", early);
        p.evolve = 0; g.setParams (p); double v = 1; for (int i = 0; i < 48000; ++i) v = g.next()[c]; check (std::abs (v) <= 0, "iskljucivanje vraca tacno na nulu", v);
    }
    {   // Isto mjesto u projektu daje isti pokret, i kad je pusteno od drugog trenutka.
        GenerativeParams p; p.drift = 1; p.evolve = 0.5; GenerativeEngine a, b; a.setParams (p); b.setParams (p); a.prepare (48000); b.prepare (48000); for (int i = 0; i < 99999; ++i) b.next(); double ppq = 16, d = 0; for (int k = 0; k < 400; ++k) { a.beginBlock ({ true, 120, ppq, true }, 256); b.beginBlock ({ true, 120, ppq, true }, 256); for (int i = 0; i < 256; ++i) { const double x = a.next()[1], y = b.next()[1]; if (k > 200) d = std::max (d, std::abs (x - y)); } ppq += 256 * 2.0 / 48000; } check (d < 1e-4, "ponovljivo renderovanje", d);
        double jump = 0, prev = a.next()[1]; for (int k = 0; k < 3000; ++k) { a.beginBlock ({ true, 60.0 + k * 0.04, ppq, true }, 256); for (int i = 0; i < 256; ++i) { const double x = a.next()[1]; jump = std::max (jump, std::abs (x - prev)); prev = x; } ppq += 256 * (60.0 + k * 0.04) / 60 / 48000; } check (jump < 0.001, "automatizacija tempa ne trza", jump);
    }

    std::puts ("[5] U zvuku: iskljuceno je neutralno, bez klikova");
    {
        const auto s = sine (200, 0.3, 48000); EngineParams e; const auto ref = render (e, { s, s }); e.generative.on.fill (true); check (render (e, { s, s }).L == ref.L, "nula Drift i Evolve"); e.generative.drift = 0.8; e.generative.rateHz = 2; const auto y = render (e, { s, s }); check (y.L != ref.L, "Drift mijenja zvuk"); check (y.L == render (e, { s, s }, 1).L && y.L == render (e, { s, s }, 2048).L, "velicina bloka");
        e = open(); FilterEngine g; g.prepare (48000, e); double p1 = 0, p2 = 0, p3 = 0, mx = 0; int n = 0; for (int b = 0; b < 900; ++b) { if (b == 100) e.stereo.width = 0; if (b == 200) e.stereo.width = 2; if (b == 300) e.stereo.monoBelowHz = 300; if (b == 400) e.stereo.mode = StereoMode::MidOnly; if (b == 500) e.stereo.mode = StereoMode::SideOnly; if (b == 600) e.stereo.mode = StereoMode::Stereo; if (b == 700) e.stereo.monoBelowHz = 0; g.setParams (e); float a[64], c[64]; for (int k = 0; k < 64; ++k) { a[k] = (float) (0.3 * std::sin (2 * kPi * 100 * (n + k) / 48000)); c[k] = 0.3f * a[k]; } n += 64; float* ch[2] { a, c }; g.process (ch, 2, 64); for (float v : a) { if (b > 10) mx = std::max (mx, std::abs (v - 3 * p1 + 3 * p2 - p3)); p3 = p2; p2 = p1; p1 = v; } } check (mx < 0.004, "bez klikova", mx);
        float mono[64] {}; float* one[1] { mono }; e.stereo.mode = StereoMode::SideOnly; g.setParams (e); g.process (one, 1, 64); check (std::isfinite (mono[63]), "mono traka radi");
    }
    std::puts ("[6] CPU: Moog, stereo LFO i Drift");
    { EngineParams e; e.generative.drift = 0.5; e.mod.slots[0] = { ModSource::Lfo1, ModDest::Cutoff, 0.5, ModSource::None }; e.mod.lfo[0].stereo = 0.5; const auto s = sine (110, 0.4, 192000); const auto t = std::chrono::steady_clock::now(); render (e, { s, s }); std::printf ("  %.1f %%\n", 100 * std::chrono::duration<double> (std::chrono::steady_clock::now() - t).count() / 4); }
    std::printf ("\n%d provjera, %d neuspjelih\n", checks, failures); return failures > 0 ? 1 : 0;
}
