#pragma once
// Drift i Evolve: sporo, neponovljivo kretanje izabranih parametara unutar zadate granice.
//
// Drift luta oko trenutnog podesavanja. Evolve krece od nule i vremenom zvuk odvodi sve dalje.
// Oba su funkcije vremena, a vrijeme se uzima iz projekta kad transport krene, pa svako
// renderovanje od istog mjesta daje isti rezultat.
#include "Modulation.h"

namespace fa::dsp
{
constexpr int kNumGenTargets = 8;
constexpr ModDest kGenTargets[kNumGenTargets] { ModDest::Cutoff, ModDest::Resonance, ModDest::Drive, ModDest::Response, ModDest::Morph,
                                                ModDest::FbAmount, ModDest::SpecPosition, ModDest::StereoWidth };

struct GenerativeParams
{
    double drift = 0.0;            // 0..1
    double rateHz = 0.2;           // novih ciljeva u sekundi
    double chance = 1.0;           // vjerovatnoca da se pokret desi; inace vrijednost miruje
    double evolve = 0.0;           // 0..1
    double timeSeconds = 60.0;     // koliko brzo se Evolve razvija
    double limit = 0.5;            // najveci ukupni pomak, 1 = pola punog raspona modulacije
    std::array<bool, kNumGenTargets> on { true, true };
};

class GenerativeEngine
{
public:
    using Sums = std::array<double, kNumModDests>;

    void prepare (double sampleRate) noexcept
    {
        sr = sampleRate;
        slew = 1.0 - std::exp (-1.0 / (0.030 * sr));
        time = expectedPpq = 0.0; wasPlaying = false; countdown = 0; idle = true;
        target.fill (0.0); value.fill (0.0); output.fill (0.0);
    }
    void setParams (const GenerativeParams& np) noexcept { p = np; }
    void restart() noexcept { time = 0.0; countdown = 0; }

    void beginBlock (const Transport& t, int numSamples) noexcept
    {
        if (t.playing)
        {
            // Na startu i pri skoku vrijeme dolazi iz pozicije (dva takta u sekundi). Izmedju tece ravnomjerno,
            // pa automatizacija tempa ne trza kretanje.
            if (! wasPlaying || std::abs (t.ppq - expectedPpq) > 0.1) { time = std::max (0.0, 0.5 * t.ppq); countdown = 0; }
            expectedPpq = t.ppq + numSamples * t.bpm / 60.0 / sr;
        }
        wasPlaying = t.playing;
    }

    const Sums& next() noexcept
    {
        const bool active = p.drift > 0.0 || p.evolve > 0.0;
        if (! active && idle) { time += 1.0 / sr; return output; }

        if (--countdown < 0)
        {
            countdown = 31;
            for (int i = 0; i < kNumGenTargets; ++i)
            {
                const auto n = (size_t) i;
                double v = 0.0;
                if (active && p.on[n])
                {
                    if (p.drift > 0.0)  v += p.drift * walk (time * p.rateHz, 0x10u + (std::uint64_t) i, p.chance);
                    if (p.evolve > 0.0) v += p.evolve * (1.0 - std::exp (-time / p.timeSeconds)) * walk (3.0 * time / p.timeSeconds, 0x90u + (std::uint64_t) i, 1.0);
                    v = std::clamp (v, -1.0, 1.0) * p.limit * 0.5 * kModRange[(size_t) kGenTargets[n]];
                }
                target[n] = v;
            }
        }
        time += 1.0 / sr;
        idle = ! active;
        for (int i = 0; i < kNumGenTargets; ++i)
        {
            const auto n = (size_t) i;
            value[n] += slew * (target[n] - value[n]);
            if (std::abs (target[n] - value[n]) < 1.0e-9) value[n] = target[n];
            idle = idle && std::abs (value[n]) <= 0.0;
            output[(size_t) kGenTargets[n]] = value[n];
        }
        return output;
    }

private:
    static double noise (std::uint64_t seed, std::int64_t i) noexcept
    {
        auto h = (std::uint64_t) i * 0x9E3779B97F4A7C15ull + seed * 0xD1B54A32D192ED03ull;
        h ^= h >> 30; h *= 0xBF58476D1CE4E5B9ull; h ^= h >> 27; h *= 0x94D049BB133111EBull; h ^= h >> 31;
        return (double) (h >> 11) / 4503599627370496.0 - 1.0;
    }
    // Cilj u i-toj tacki; ako se pokret nije desio, vazi prethodni. Prije pocetka je nula.
    static double point (std::int64_t i, std::uint64_t seed, double chance) noexcept
    {
        for (int back = 0; back < 200 && i > 0; ++back, --i)
            if (0.5 * (noise (seed + 0x1000u, i) + 1.0) < chance) return noise (seed, i);
        return 0.0;
    }
    static double walk (double x, std::uint64_t seed, double chance) noexcept
    {
        const double whole = std::floor (x), t = x - whole;
        const double a = point ((std::int64_t) whole, seed, chance), b = point ((std::int64_t) whole + 1, seed, chance);
        return a + (b - a) * t * t * (3.0 - 2.0 * t);
    }

    GenerativeParams p;
    double sr = 48000.0, slew = 0.001, time = 0.0, expectedPpq = 0.0;
    bool wasPlaying = false, idle = true;
    int countdown = 0;
    std::array<double, kNumGenTargets> target {}, value {};
    Sums output {};
};
}
