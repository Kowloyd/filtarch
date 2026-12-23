#pragma once
// LFO od 0.01 Hz do audio opsega. Vrijednost je cista funkcija pozicije (broja ciklusa),
// pa isti polozaj u projektu uvijek daje isti rezultat, ukljucujuci Random i S&H.
#include "FastMath.h"

namespace fa::dsp
{
// Redoslijed je dio formata sesije.
enum class LfoShape { Sine, Triangle, SawUp, SawDown, Square, Random, SampleHold, Complex };
constexpr int kNumLfoShapes = 8;

// Duzina ciklusa u cetvrtinama.
constexpr double kDivisions[] { 32, 16, 8, 4, 3, 2, 4.0 / 3, 1.5, 1, 2.0 / 3, 0.75, 0.5, 1.0 / 3, 0.375, 0.25, 1.0 / 6, 0.125, 0.0625 };
constexpr int kNumDivisions = 18;

struct Transport
{
    bool   playing = false;
    double bpm = 120.0;
    double ppq = 0.0;      // pozicija prvog uzorka bloka, u cetvrtinama
    bool   available = false;   // host salje poziciju
};

struct LfoParams
{
    double rateHz = 1.0;
    double depth = 1.0;       // 0..1
    double glide = 0.0;       // 0..1, dio koraka u kojem traje prelaz
    double phase = 0.0;       // 0..1
    LfoShape shape = LfoShape::Sine;
    bool   sync = false;
    int    division = 8;
    bool   unipolar = false;
    double stereo = 0.0;      // fazni pomak desnog kanala, 0..1 ciklusa
};

class Lfo
{
public:
    explicit Lfo (std::uint32_t s) noexcept : seed (s) {}

    void prepare (double sampleRate, const LfoParams& initial) noexcept
    {
        sr = sampleRate;
        for (auto* s : { &depth, &glide, &phase, &stereo }) s->prepare (sr, 8.0);
        decay = std::exp (-1.0 / (0.004 * sr));
        setParams (initial);
        for (auto* s : { &depth, &glide, &phase, &stereo }) s->snapToTarget();
        shape = p.shape; uni = p.unipolar;
        position = 0.0; offset = offsetR = 0.0; last = lastR = 0.0; primed = false;
    }

    void setParams (const LfoParams& np) noexcept
    {
        p = np;
        depth.setTarget (p.depth); glide.setTarget (p.glide); phase.setTarget (p.phase); stereo.setTarget (p.stereo);
    }

    // Poziva se na pocetku bloka. Dok transport radi, pozicija dolazi od hosta,
    // pa skok, loop i promjena tempa ne mogu razdvojiti LFO i projekat.
    void beginBlock (const Transport& t) noexcept
    {
        bpm = t.bpm > 1.0 ? t.bpm : 120.0;
        if (p.sync && t.playing)
        {
            const double target = t.ppq / kDivisions[p.division];
            if (std::abs (target - position) > 1.0e-3) jumped = true;
            position = target;
        }
        if (p.shape != shape || p.unipolar != uni) { shape = p.shape; uni = p.unipolar; jumped = true; }
    }

    // rateOct i depthMod dolaze iz matrice. U sync rezimu se brzina ne modulira.
    double next (double rateOct, double depthMod) noexcept
    {
        double hz = p.rateHz;
        if (p.sync) hz = bpm / 60.0 / kDivisions[p.division];
        else if (rateOct < 0.0 || rateOct > 0.0) hz *= std::exp2 (rateOct);
        return render (position, std::clamp (hz, 0.001, kMaxRateHz) / sr, depthMod, true);
    }

    // Vezani rezim: koristi takt drugog LFO-a, a zadrzava svoj oblik, fazu i dubinu.
    double nextLinked (const Lfo& master, double depthMod) noexcept
    {
        position = master.renderedPosition;
        return render (position, master.increment, depthMod, false);
    }

    // Vrijednost za desni kanal u istom trenutku. Bez pomaka je jednaka lijevoj.
    double right() const noexcept { return lastR; }
    bool isStereo() const noexcept { return stereo.current() > 0.0 || p.stereo > 0.0; }

    double phaseNow() const noexcept { return shownPhase; }

    static constexpr double kMaxRateHz = 4000.0;

    // Oblik u [-1, 1]. inc = ciklusa po uzorku; skokovi traju najmanje dva uzorka da ogranice aliasing.
    double shapeAt (LfoShape sh, double pos, double inc, double gl) const noexcept
    {
        const double fl = std::floor (pos), x = pos - fl;
        const auto idx = (std::int64_t) fl;
        const double edge = 2.0 * inc;
        const auto ramp = [] (double t) { t = std::clamp (t, 0.0, 1.0); return t * t * (3.0 - 2.0 * t); };
        const auto sine = [] (double c) { return std::sin (2.0 * kPi * c); };
        const auto tri  = [] (double c) { c += 0.25; c -= std::floor (c); return 1.0 - 4.0 * std::abs (c - 0.5); };

        switch (sh)
        {
            case LfoShape::Triangle: { const double t = tri (x); return t + gl * (sine (x) - t); }
            case LfoShape::SawUp:
            case LfoShape::SawDown:
            {
                // Povratak traje najvise pola ciklusa, pa oblik uvijek zadrzava puni opseg.
                const double r = std::clamp (0.5 * gl, std::min (edge, 0.5), 0.5);
                const double v = x < r ? 1.0 - 2.0 * ramp (x / r) : 2.0 * (x - r) / (1.0 - r) - 1.0;
                return sh == LfoShape::SawUp ? v : -v;
            }
            case LfoShape::Square:
            {
                const double w = std::clamp (0.5 * gl, std::min (edge, 0.5), 0.5);
                return x < 0.5 ? 2.0 * ramp (x / w) - 1.0 : 1.0 - 2.0 * ramp ((x - 0.5) / w);
            }
            case LfoShape::SampleHold:
            {
                const double a = noise (idx - 1), b = noise (idx);
                return a + (b - a) * ramp (x / std::clamp (gl, std::min (edge, 1.0), 1.0));
            }
            case LfoShape::Random:
            {
                // glide 0 = prave linije, 1 = zaobljena kriva kroz iste tacke
                const double a = noise (idx - 1), b = noise (idx), c = noise (idx + 1), d = noise (idx + 2);
                const double lin = b + (c - b) * x;
                const double cub = b + 0.5 * x * (c - a + x * (2 * a - 5 * b + 4 * c - d + x * (3 * (b - c) + d - a)));
                return std::clamp (lin + gl * (cub - lin), -1.0, 1.0);
            }
            case LfoShape::Complex:  return (sine (x) + 0.5 * sine (3.0 * x) + 0.4 * tri (2.0 * x)) / 1.55;
            case LfoShape::Sine:
            default:                 return sine (x);
        }
    }

private:
    double noise (std::int64_t i) const noexcept
    {
        auto h = (std::uint64_t) i * 0x9E3779B97F4A7C15ull + seed;
        h ^= h >> 30; h *= 0xBF58476D1CE4E5B9ull; h ^= h >> 27; h *= 0x94D049BB133111EBull; h ^= h >> 31;
        return (double) (h >> 11) / 4503599627370496.0 - 1.0;
    }

    double render (double pos, double inc, double depthMod, bool advance) noexcept
    {
        renderedPosition = pos; increment = inc;
        const double at = pos + phase.next();
        const double gl = glide.next(), amount = std::clamp (depth.next() + depthMod, 0.0, 1.0), apart = stereo.next();
        const auto valueAt = [&] (double where) { const double s = shapeAt (shape, where, inc, gl); return (uni ? 0.5 * (s + 1.0) : s) * amount; };
        double v = valueAt (at), w = apart > 0.0 ? valueAt (at + apart) : v;

        // Skok pozicije ili oblika: razlika se ugasi za nekoliko milisekundi umjesto klika.
        if (jumped) { if (primed) { offset = last - v; offsetR = lastR - w; } jumped = false; }
        v += offset;
        offset *= decay;
        if (std::abs (offset) < 1.0e-6) offset = 0.0;
        w += offsetR;
        offsetR *= decay;
        if (std::abs (offsetR) < 1.0e-6) offsetR = 0.0;

        last = v; lastR = w; primed = true;
        shownPhase = at - std::floor (at);
        if (advance) position += inc;
        return v;
    }

    LfoParams p;
    std::uint32_t seed;
    double sr = 48000.0, bpm = 120.0;
    double position = 0.0, renderedPosition = 0.0, increment = 0.0, shownPhase = 0.0;
    double offset = 0.0, offsetR = 0.0, last = 0.0, lastR = 0.0, decay = 0.99;
    bool jumped = false, primed = false, uni = false;
    LfoShape shape = LfoShape::Sine;
    Smoother depth, glide, phase, stereo;
};
}
