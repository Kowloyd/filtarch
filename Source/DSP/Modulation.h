#pragma once
// Modulaciona matrica: izvor -> odrediste, kolicina sa predznakom i opcioni izvor za skaliranje.
#include "Lfo.h"
#include <array>

namespace fa::dsp
{
// Nove stavke se dodaju samo na kraj.
enum class ModSource { None, Lfo1, Lfo2 };
constexpr int kNumModSources = 3;

enum class ModDest { None, Cutoff, Resonance, Drive, Response, Morph, OffsetB, ResponseB, Mix, Output,
                     Lfo1Rate, Lfo2Rate, Lfo1Depth, Lfo2Depth, SeqAmount,
                     FbAmount, FbFrequency, SatDrive, SatCharacter,
                     SpecPosition, SpecShift, SpecDeform, SpecResonance, SpecMix, StereoWidth };
constexpr int kNumModDests = 25;
constexpr int kNumModSlots = 8;

// Raspon odredista pri kolicini od 100 %.
constexpr double kModRange[kNumModDests] { 0, 5 /*okt*/, 1, 24 /*dB*/, 3, 1, 48 /*polutona*/, 3, 1, 12 /*dB*/, 4 /*okt*/, 4, 1, 1, 1,
                                           1, 4 /*okt*/, 24 /*dB*/, 1,
                                           4 /*okt*/, 1000 /*Hz*/, 1, 1, 1, 1 };

struct ModSlot
{
    ModSource source = ModSource::None;
    ModDest   dest = ModDest::None;
    double    amount = 0.0;              // -1..1
    ModSource scale = ModSource::None;
};

struct ModulationParams
{
    LfoParams lfo[2];
    bool lfo2Linked = false;
    std::array<ModSlot, kNumModSlots> slots {};
};

class ModulationEngine
{
public:
    void prepare (double sr, const ModulationParams& initial) noexcept
    {
        p = initial;
        lfo1.prepare (sr, p.lfo[0]); lfo2.prepare (sr, p.lfo[1]);
        for (int i = 0; i < kNumModSlots; ++i)
        {
            auto& a = amounts[(size_t) i];
            a.prepare (sr, 8.0); a.setTarget (activeAmount (p.slots[(size_t) i])); a.snapToTarget();
            routes[(size_t) i] = p.slots[(size_t) i];
        }
        sums.fill (0.0); values.fill (0.0);
    }

    void setParams (const ModulationParams& np) noexcept
    {
        p = np;
        lfo1.setParams (p.lfo[0]); lfo2.setParams (p.lfo[1]);
    }

    void beginBlock (const Transport& t) noexcept
    {
        lfo1.beginBlock (t); lfo2.beginBlock (t);
        used.fill (false);
        for (int i = 0; i < kNumModSlots; ++i)
        {
            const auto& r = p.slots[(size_t) i];
            for (auto d : { r.dest, routes[(size_t) i].dest }) used[(size_t) d] = true;
        }
    }

    // Jedan uzorak osnovne frekvencije. Vraca zbir po odredistu u njegovim jedinicama.
    // depthScale: traka Mod Depth u sekvenceru, 1 = bez promjene.
    const std::array<double, kNumModDests>& next (double depthScale = 1.0, const std::array<double, kNumModDests>* generative = nullptr) noexcept
    {
        const auto at = [this] (ModDest d) { return sums[(size_t) d]; };
        const double l1 = lfo1.next (at (ModDest::Lfo1Rate), at (ModDest::Lfo1Depth));
        const double l2 = p.lfo2Linked ? lfo2.nextLinked (lfo1, at (ModDest::Lfo2Depth))
                                       : lfo2.next (at (ModDest::Lfo2Rate), at (ModDest::Lfo2Depth));
        values = { 0.0, l1, l2 };
        stereo = lfo1.isStereo() || lfo2.isStereo();
        const std::array<double, kNumModSources> right { 0.0, lfo1.right(), lfo2.right() };
        if (generative != nullptr) sums = *generative; else sums.fill (0.0);
        if (stereo) sumsR = sums;

        for (size_t i = 0; i < (size_t) kNumModSlots; ++i)
        {
            // Promjena veze: stara kolicina se prvo spusti na nulu, pa se veza zamijeni bez klika.
            const auto& want = p.slots[i];
            auto& r = routes[i];
            const bool same = r.source == want.source && r.dest == want.dest && r.scale == want.scale;
            amounts[i].setTarget (same ? activeAmount (want) : 0.0);
            const double a = amounts[i].next();
            if (! same && std::abs (a) < 1.0e-4) { r = want; continue; }
            if (r.source == ModSource::None || r.dest == ModDest::None) { if (! same) r = want; continue; }

            const auto routed = [&] (const std::array<double, kNumModSources>& from)
            {
                double v = from[(size_t) r.source] * a * depthScale;
                if (r.scale != ModSource::None)
                {
                    const double s = from[(size_t) r.scale];
                    v *= isUnipolar (r.scale) ? s : 0.5 * (s + 1.0);
                }
                return v * kModRange[(size_t) r.dest];
            };
            sums[(size_t) r.dest] += routed (values);
            if (stereo) sumsR[(size_t) r.dest] += routed (right);
        }
        return sums;
    }

    bool isUsed (ModDest d) const noexcept { return used[(size_t) d]; }
    double value (ModSource s) const noexcept { return values[(size_t) s]; }
    double sum (ModDest d) const noexcept { return sums[(size_t) d]; }
    // Zbir za desni kanal; razlikuje se samo kad neki LFO ima stereo pomak.
    const std::array<double, kNumModDests>& rightSums() const noexcept { return stereo ? sumsR : sums; }
    bool isStereo() const noexcept { return stereo; }
    double lfoPhase (int i) const noexcept { return i == 0 ? lfo1.phaseNow() : lfo2.phaseNow(); }

private:
    static double activeAmount (const ModSlot& s) noexcept
    {
        return s.source == ModSource::None || s.dest == ModDest::None ? 0.0 : std::clamp (s.amount, -1.0, 1.0);
    }
    bool isUnipolar (ModSource s) const noexcept
    {
        return s == ModSource::Lfo1 ? p.lfo[0].unipolar : s == ModSource::Lfo2 && p.lfo[1].unipolar;
    }

    ModulationParams p;
    Lfo lfo1 { 0x51A7u }, lfo2 { 0xC0DEu };
    std::array<ModSlot, kNumModSlots> routes {};
    std::array<Smoother, kNumModSlots> amounts;
    std::array<double, kNumModDests> sums {}, sumsR {};
    bool stereo = false;
    std::array<double, kNumModSources> values {};
    std::array<bool, kNumModDests> used {};
};
}
