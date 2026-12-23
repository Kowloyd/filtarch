#pragma once
// Izmjene obrasca na zahtjev korisnika. Poziva ih interfejs, nikad audio nit.
#include "Sequencer.h"

namespace fa::dsp
{
class PatternRandom
{
public:
    explicit PatternRandom (std::uint32_t seed) noexcept : state (seed == 0 ? 0x9E3779B9u : seed) {}
    double next() noexcept      // [0, 1)
    {
        state ^= state << 13; state ^= state >> 17; state ^= state << 5;
        return (double) state / 4294967296.0;
    }
    int below (int n) noexcept { return (int) (next() * n); }
private:
    std::uint32_t state;
};

using LaneSelection = std::array<bool, kNumSeqLanes>;

// Motiv od cetiri koraka se ponavlja, a svako ponavljanje mijenja najvise dva koraka.
// Cutoff ide po pentatonici, pa sekvenca zvuci smisleno i kad filter samoosciluje.
inline SequenceData randomizePattern (SequenceData d, const LaneSelection& lanes, std::uint32_t seed) noexcept
{
    PatternRandom rnd (seed);
    constexpr int kMotif = 4;
    constexpr int kScale[] { 0, 3, 5, 7, 10 };
    // Puna traka je pet oktava, a pocetna kolicina trake 50 %: tada 1/30 vrijedi tacno jedan poluton.
    const auto cutoff = [&] (bool accent)
    {
        const int octave = accent ? 1 : rnd.below (2) - 1;
        return (float) (12 * octave + kScale[rnd.below (5)]) / 30.0f;
    };
    const auto level = [&] (bool accent)
    {
        constexpr float kLevels[] { -0.5f, 0.0f, 0.0f, 0.25f, 0.5f, 1.0f };
        return kLevels[accent ? 3 + rnd.below (3) : rnd.below (5)];
    };

    for (int l = 0; l < kNumSeqLanes; ++l)
    {
        if (! lanes[(size_t) l]) continue;
        const bool pitched = l == (int) SeqLane::Cutoff;
        const int accentAt = rnd.below (kMotif);
        float motif[kMotif] {};
        for (int i = 0; i < kMotif; ++i) motif[i] = pitched ? cutoff (i == accentAt) : level (i == accentAt);

        for (int i = 0; i < kMaxSteps; ++i) d[(size_t) i].value[(size_t) l] = std::clamp (motif[i % kMotif], -1.0f, 1.0f);
        for (int bar = 1; bar < kMaxSteps / kMotif; ++bar)
            for (int change = rnd.below (3); change > 0; --change)
            {
                const auto i = (size_t) (bar * kMotif + rnd.below (kMotif));
                d[i].value[(size_t) l] = std::clamp (pitched ? cutoff (false) : level (false), -1.0f, 1.0f);
            }
    }
    // Ritam: jaki koraci uvijek sviraju, ostali povremeno izostanu.
    for (int i = 0; i < kMaxSteps; ++i)
    {
        auto& s = d[(size_t) i];
        const bool strong = i % kMotif == 0;
        s.active = strong || rnd.next() > 0.15;
        s.probability = strong || rnd.next() > 0.2 ? 1.0f : 0.6f;
    }
    return d;
}

// Mala promjena: najvise cetvrtina koraka u prvih `steps`, uvijek bar jedan po izabranoj traci.
inline SequenceData mutatePattern (SequenceData d, const LaneSelection& lanes, int steps, std::uint32_t seed) noexcept
{
    PatternRandom rnd (seed);
    steps = std::clamp (steps, 1, kMaxSteps);
    for (int l = 0; l < kNumSeqLanes; ++l)
    {
        if (! lanes[(size_t) l]) continue;
        for (int change = 1 + rnd.below (std::max (1, steps / 4)); change > 0; --change)
        {
            auto& v = d[(size_t) rnd.below (steps)].value[(size_t) l];
            v = std::clamp (v + (float) (rnd.next() - 0.5) * 0.6f, -1.0f, 1.0f);
        }
    }
    return d;
}
}
