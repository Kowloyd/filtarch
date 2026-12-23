#pragma once
// Sekvencer do 32 koraka sa sest traka.
//
// Izlaz je funkcija pozicije: isti polozaj u projektu uvijek daje isti korak, istu vjerovatnocu i
// istu evoluciju. Zato skok, loop i promjena tempa u DAW-u ne mogu razdvojiti sekvencu i projekat,
// a svako renderovanje zvuci isto.
#include "Lfo.h"
#include <array>
#include <atomic>

namespace fa::dsp
{
// Redoslijed traka i izbora je dio formata sesije. Nove stavke idu na kraj.
enum class SeqLane { Cutoff, Resonance, Drive, Response, Morph, ModDepth };
constexpr int kNumSeqLanes = 6;
constexpr int kMaxSteps = 32;

enum class SeqTransition { Step, Glide, Smooth };
enum class SeqDirection { Forward, Reverse, PingPong, Random, Alternate };

struct SequenceStep
{
    std::array<float, kNumSeqLanes> value {};   // -1..1, 0 = bez promjene
    float probability = 1.0f;
    bool  active = true;
    int   transition = 0;                       // 0 = globalni izbor, 1..3 = Step, Glide, Smooth
};
using SequenceData = std::array<SequenceStep, kMaxSteps>;

// Obrazac koji interfejs mijenja dok audio nit svira. Svako polje je atomicno, pa nema zakljucavanja.
class SequenceStore
{
public:
    SequenceStore() noexcept { set (SequenceData {}); }

    void set (const SequenceData& d) noexcept
    {
        for (int i = 0; i < kMaxSteps; ++i) setStep (i, d[(size_t) i]);
    }
    SequenceData get() const noexcept
    {
        SequenceData d;
        for (int i = 0; i < kMaxSteps; ++i)
        {
            auto& s = d[(size_t) i];
            for (int l = 0; l < kNumSeqLanes; ++l) s.value[(size_t) l] = value (i, l);
            s.probability = probability (i); s.active = active (i); s.transition = transition (i);
        }
        return d;
    }
    void setStep (int i, const SequenceStep& s) noexcept
    {
        for (int l = 0; l < kNumSeqLanes; ++l) setValue (i, l, s.value[(size_t) l]);
        setProbability (i, s.probability); setActive (i, s.active); setTransition (i, s.transition);
    }

    float value (int i, int lane) const noexcept { return values[i][lane].load (std::memory_order_relaxed); }
    float probability (int i) const noexcept     { return probabilities[i].load (std::memory_order_relaxed); }
    bool  active (int i) const noexcept          { return actives[i].load (std::memory_order_relaxed); }
    int   transition (int i) const noexcept      { return transitions[i].load (std::memory_order_relaxed); }

    void setValue (int i, int lane, float v) noexcept { values[i][lane].store (std::clamp (v, -1.0f, 1.0f), std::memory_order_relaxed); }
    void setProbability (int i, float v) noexcept     { probabilities[i].store (std::clamp (v, 0.0f, 1.0f), std::memory_order_relaxed); }
    void setActive (int i, bool v) noexcept           { actives[i].store (v, std::memory_order_relaxed); }
    void setTransition (int i, int v) noexcept        { transitions[i].store (std::clamp (v, 0, 3), std::memory_order_relaxed); }

private:
    std::atomic<float> values[kMaxSteps][kNumSeqLanes];
    std::atomic<float> probabilities[kMaxSteps];
    std::atomic<bool>  actives[kMaxSteps];
    std::atomic<int>   transitions[kMaxSteps];
};

struct SequencerParams
{
    bool   run = false;
    bool   sync = true;
    bool   hold = false;              // zamrzava trenutne vrijednosti
    bool   keepPrevious = true;       // preskocen korak zadrzava prethodnu vrijednost
    int    steps = 16;                // 1..32
    int    loopStart = 0, loopEnd = kMaxSteps - 1;   // od nule
    double rateHz = 4.0;              // koraka u sekundi kad sync nije ukljucen
    int    division = 14;             // 1/16
    double swing = 0.0;               // 0..1; pri 1 je prvi korak para tri puta duzi
    double gate = 1.0;                // 0..1
    double probability = 1.0;         // mnozi vjerovatnocu svakog koraka
    double humanize = 0.0;
    SeqDirection direction = SeqDirection::Forward;
    SeqTransition transition = SeqTransition::Step;
    double transitionTime = 0.5;      // dio koraka
    double morph = 0.0;               // 0 = obrazac A, 1 = obrazac B
    double evolve = 0.0;
    double amount = 1.0;
    std::array<bool, kNumSeqLanes>   laneOn { true, false, false, false, false, false };
    std::array<double, kNumSeqLanes> laneAmount { 0.5, 0.5, 0.5, 0.5, 0.5, 0.5 };
};

class Sequencer
{
public:
    void setStores (const SequenceStore* a, const SequenceStore* b) noexcept { storeA = a; storeB = b; }

    void prepare (double sampleRate, const SequencerParams& initial) noexcept
    {
        sr = sampleRate;
        slew = 1.0 - std::exp (-1.0 / (0.001 * sr));
        amount.prepare (sr, 8.0);
        p = initial;
        amount.setTarget (p.amount); amount.snapToTarget();
        position = origin = increment = 0.0;
        wasPlaying = false; dirty = true; cachedStep = 0;
        raw.fill (0.0); output.fill (0.0);
    }

    void setParams (const SequencerParams& np) noexcept
    {
        if (np.run && ! p.run && ! np.sync) { position = 0.0; origin = 0.0; }
        p = np;
        amount.setTarget (p.amount);
        dirty = true;
    }

    // Vraca sekvencu na prvi korak i ponistava dotadasnju evoluciju.
    void restart() noexcept { restartPending = true; }

    void beginBlock (const Transport& t) noexcept
    {
        const double beats = kDivisions[p.division];
        const double bpm = t.bpm > 1.0 ? t.bpm : 120.0;
        const bool playing = p.sync && t.playing;

        if (playing)
        {
            if (! wasPlaying) origin = 0.0;      // novo pokretanje transporta: opet zakljucano na projekat
            position = t.ppq / beats;
        }
        wasPlaying = playing;

        // Uz sync sekvencer staje zajedno sa transportom. Bez transporta (Standalone) radi slobodno.
        const bool stopped = p.sync && t.available && ! t.playing;
        increment = stopped ? 0.0 : p.sync ? bpm / 60.0 / beats / sr : p.rateHz / sr;

        if (restartPending) { origin = position; restartPending = false; }
        dirty = true;                            // izmjene obrasca se cuju najkasnije u sljedecem bloku
    }

    // Jedan uzorak. Vrijednosti su -1..1, vec pomnozene kolicinom trake i ukupnom kolicinom.
    const std::array<double, kNumSeqLanes>& next (double amountMod) noexcept
    {
        const double total = std::clamp (amount.next() + amountMod, 0.0, 1.0);

        if (p.run && ! p.hold)
        {
            std::int64_t k = 0;
            double x = 0.0;
            locate (position - origin, k, x);
            if (dirty || k != cachedStep) refresh (k);
            for (int l = 0; l < kNumSeqLanes; ++l) raw[(size_t) l] = evaluate (l, x);
        }
        // Uz sync pozicija tece i tokom Hold, pa se sekvenca poslije vraca na pravo mjesto.
        if (p.run && (! p.hold || p.sync)) position += increment;

        for (size_t l = 0; l < (size_t) kNumSeqLanes; ++l)
        {
            const double target = p.run && p.laneOn[l] ? raw[l] * p.laneAmount[l] * total : 0.0;
            output[l] += slew * (target - output[l]);      // 1 ms: uklanja klik kod naglih koraka
            if (std::abs (target - output[l]) < 1.0e-9) output[l] = target;
        }
        return output;
    }

    int  currentStep() const noexcept { return p.run && storeA != nullptr ? indexOf (cachedStep) : -1; }
    bool drives (SeqLane l) const noexcept { return p.run && p.laneOn[(size_t) l]; }
    double value (SeqLane l) const noexcept { return output[(size_t) l]; }

    // Redni broj koraka (od nule) za k-ti otkucaj sekvence. Javno zbog testova.
    int indexOf (std::int64_t k) const noexcept
    {
        const int first = firstStep(), n = loopLength();
        std::int64_t i = 0;
        switch (p.direction)
        {
            case SeqDirection::Reverse:  i = n - 1 - wrap (k, n); break;
            case SeqDirection::PingPong:
            {
                const std::int64_t period = std::max (1, 2 * n - 2);
                i = wrap (k, period);
                if (i >= n) i = period - i;
                break;
            }
            case SeqDirection::Random:
                i = (std::int64_t) (0.5 * (hashNoise (kSeedOrder, k) + 1.0) * n);
                i = std::clamp<std::int64_t> (i, 0, n - 1);
                break;
            case SeqDirection::Alternate:        // 1, N, 2, N-1, 3 ...
                i = wrap (k, n);
                i = (i % 2 == 0) ? i / 2 : n - 1 - i / 2;
                break;
            case SeqDirection::Forward:
            default:                     i = wrap (k, n); break;
        }
        return first + (int) i;
    }

private:
    static constexpr std::uint64_t kSeedOrder = 0x11, kSeedChance = 0x22, kSeedHuman = 0x33, kSeedTiming = 0x44, kSeedEvolve = 0x5500;

    static double hashNoise (std::uint64_t seed, std::int64_t i) noexcept     // [-1, 1)
    {
        auto h = (std::uint64_t) i * 0x9E3779B97F4A7C15ull + seed * 0xD1B54A32D192ED03ull;
        h ^= h >> 30; h *= 0xBF58476D1CE4E5B9ull; h ^= h >> 27; h *= 0x94D049BB133111EBull; h ^= h >> 31;
        return (double) (h >> 11) / 4503599627370496.0 - 1.0;
    }
    static std::int64_t wrap (std::int64_t a, std::int64_t m) noexcept { const auto r = a % m; return r < 0 ? r + m : r; }
    static double smooth (double t) noexcept { return t * t * t * (t * (6.0 * t - 15.0) + 10.0); }

    int firstStep() const noexcept { return std::clamp (p.loopStart, 0, std::clamp (p.steps, 1, kMaxSteps) - 1); }
    int loopLength() const noexcept
    {
        const int first = firstStep();
        return std::clamp (p.loopEnd, first, std::clamp (p.steps, 1, kMaxSteps) - 1) - first + 1;
    }

    // Swing radi na parovima: prvi korak se produzi, drugi skrati, a par traje isto.
    void locate (double pos, std::int64_t& k, double& x) const noexcept
    {
        const double pair = std::floor (pos * 0.5), f = pos - 2.0 * pair;
        const double first = 1.0 + 0.5 * p.swing;
        const auto base = 2 * (std::int64_t) pair;
        if (f < first) { k = base;     x = f / first; }
        else           { k = base + 1; x = (f - first) / (2.0 - first); }
    }

    bool plays (std::int64_t k) const noexcept
    {
        const int i = indexOf (k);
        const auto& nearest = p.morph < 0.5 ? *storeA : *storeB;
        if (! nearest.active (i)) return false;
        const double chance = p.probability * (storeA->probability (i) + p.morph * (storeB->probability (i) - storeA->probability (i)));
        return 0.5 * (hashNoise (kSeedChance, k) + 1.0) < chance;
    }

    double stepValue (std::int64_t k, int lane) const noexcept
    {
        const int i = indexOf (k);
        const double a = storeA->value (i, lane), b = storeB->value (i, lane);
        double v = a + p.morph * (b - a);

        if (p.evolve > 0.0)
        {
            // Svaki korak polako luta oko zadate vrijednosti. Na pocetku je pomak nula, a novi cilj
            // stize svakih osam prolaza, pa obrazac dugo ostaje prepoznatljiv.
            const double pass = (double) std::max<std::int64_t> (0, k / loopLength()) / 8.0;
            const double whole = std::floor (pass), t = pass - whole;
            const auto seed = kSeedEvolve + (std::uint64_t) (i * kNumSeqLanes + lane);
            const double n0 = hashNoise (seed, (std::int64_t) whole), n1 = hashNoise (seed, (std::int64_t) whole + 1);
            v += p.evolve * 0.6 * (1.0 - std::exp (-pass)) * (n0 + (n1 - n0) * t);
        }
        if (p.humanize > 0.0) v += p.humanize * 0.2 * hashNoise (kSeedHuman + (std::uint64_t) lane * 0x100, k);
        return std::clamp (v, -1.0, 1.0);
    }

    // Vrijednost na kraju k-tog koraka.
    double endValue (std::int64_t k, int lane) const noexcept
    {
        for (int back = 0; back < 128; ++back, --k)
        {
            if (plays (k)) return p.gate < 1.0 ? 0.0 : stepValue (k, lane);
            if (! p.keepPrevious) return 0.0;
        }
        return 0.0;
    }

    void refresh (std::int64_t k) noexcept
    {
        dirty = false;
        cachedStep = k;
        if (storeA == nullptr || storeB == nullptr) { from.fill (0.0); to.fill (0.0); stepPlays = false; return; }

        stepPlays = plays (k);
        delay = p.humanize * 0.15 * 0.5 * (hashNoise (kSeedTiming, k) + 1.0);
        const int own = (p.morph < 0.5 ? *storeA : *storeB).transition (indexOf (k));
        mode = own == 0 ? p.transition : (SeqTransition) (own - 1);
        for (int l = 0; l < kNumSeqLanes; ++l)
        {
            const auto i = (size_t) l;
            from[i] = endValue (k - 1, l);
            to[i] = stepPlays ? stepValue (k, l) : p.keepPrevious ? from[i] : 0.0;
        }
    }

    double shaped (double t) const noexcept
    {
        t = std::clamp (t, 0.0, 1.0);
        return mode == SeqTransition::Smooth ? smooth (t) : t;
    }
    double approach (size_t l, double x) const noexcept
    {
        if (mode == SeqTransition::Step || p.transitionTime < 1.0e-3) return to[l];
        return from[l] + (to[l] - from[l]) * shaped (x / p.transitionTime);
    }
    double evaluate (int lane, double x) const noexcept
    {
        const auto l = (size_t) lane;
        if (x < delay) return from[l];
        x = (x - delay) / (1.0 - delay);
        if (! stepPlays || p.gate >= 1.0 || x < p.gate) return approach (l, x);

        // Gate: vrijednost se vraca na nulu, istim oblikom kao i prelaz.
        if (mode == SeqTransition::Step || p.transitionTime < 1.0e-3) return 0.0;
        const double release = (1.0 - p.gate) * p.transitionTime;
        return approach (l, p.gate) * (1.0 - shaped ((x - p.gate) / release));
    }

    SequencerParams p;
    const SequenceStore* storeA = nullptr;
    const SequenceStore* storeB = nullptr;
    double sr = 48000.0, slew = 0.02, position = 0.0, origin = 0.0, increment = 0.0, delay = 0.0;
    std::int64_t cachedStep = 0;
    bool wasPlaying = false, restartPending = false, dirty = true, stepPlays = false;
    SeqTransition mode = SeqTransition::Step;
    std::array<double, kNumSeqLanes> from {}, to {}, raw {}, output {};
    Smoother amount;
};
}
