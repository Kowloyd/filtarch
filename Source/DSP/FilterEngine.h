#pragma once
// Stereo filter: glacanje parametara, oversampling, dva modela sa morfiranjem i mix.
// Ne zavisi od JUCE-a. prepare() se zove van audio niti; process() ne alocira i ne zakljucava.
#include "FilterVoice.h"
#include "Oversampler.h"
#include <initializer_list>

namespace fa::dsp
{
struct EngineParams
{
    FilterModel modelA = FilterModel::MoogLadder;
    FilterModel modelB = FilterModel::OberheimSem;
    double blend = 0.0;         // 0 = A, 1 = B
    double cutoffHz = 1000.0;
    double resonance = 0.2;     // 0..1
    double driveDb = 0.0;
    double response = 0.0;      // 0 LP, 1 Notch, 2 HP, 3 BP
    Slope slope = Slope::dB24;
    double inputDb = 0.0, outputDb = 0.0;
    double mix = 1.0;
    int oversamplingStages = 2; // 1 = 2x, 2 = 4x, 3 = 8x
    bool bypass = false;
};

class FilterEngine
{
public:
    void prepare (double sampleRate, const EngineParams& initial) noexcept
    {
        sr = sampleRate;
        for (int i = 1; i <= 3; ++i) latency[i] = (int) std::lround (Oversampler::latencyFor (i));
        for (auto* s : { &cutoff, &res, &drive, &resp, &blend, &in, &out, &mix, &byp }) s->prepare (sr, 8.0);
        fadeInc = 1.0 / (0.020 * sr);
        p = initial;
        setTargets();
        for (auto* s : { &cutoff, &res, &drive, &resp, &blend, &in, &out, &mix, &byp }) s->snapToTarget();
        for (int slot = 0; slot < 2; ++slot) slots[slot].init (slot == 0 ? p.modelA : p.modelB);
        reset();
    }

    void reset() noexcept
    {
        for (auto& o : os) { o.setStages (p.oversamplingStages); o.reset(); }
        for (auto& s : slots) s.reset();
        for (auto& d : dc) d = {};
        for (auto& c : dry) for (auto& x : c) x = 0.0;
        slope = p.slope; stages = p.oversamplingStages; duck = 1.0;
        slotBActive = false;
        updateDc();
    }

    int latencySamples (int oversamplingStages) const noexcept { return latency[std::clamp (oversamplingStages, 1, 3)]; }

    void setParams (const EngineParams& np) noexcept { p = np; setTargets(); }

    // Do dva kanala, obrada u mjestu.
    void process (float* const* ch, int numChannels, int numSamples) noexcept
    {
        numChannels = std::min (numChannels, 2);
        double buf[Oversampler::kMaxFactor];

        for (int n = 0; n < numSamples; ++n)
        {
            slots[0].request (p.modelA);
            slots[1].request (p.modelB);
            updateDiscreteChanges();

            FilterParams fp;
            fp.cutoffHz  = std::clamp (std::exp2 (cutoff.next()), 10.0, 22000.0);
            fp.resonance = res.next();
            fp.drive     = drive.next();
            fp.response  = ResponseWeights::fromPosition (resp.next());
            fp.slope     = slope;

            const double b = blend.next(), gi = in.next(), go = out.next() * duck;
            const double m = mix.next(), by = byp.next();
            const bool runA = b < 1.0, runB = b > 0.0;
            if (runB && ! slotBActive) slots[1].reset();
            slotBActive = runB;

            const int factor = os[0].factor();
            const double osr = sr * factor;
            if (runA) slots[0].setParams (fp, osr);
            if (runB) slots[1].setParams (fp, osr);

            for (int c = 0; c < numChannels; ++c)
            {
                const double raw = std::isfinite (ch[c][n]) ? (double) ch[c][n] : 0.0;
                os[c].up (raw * gi, buf);
                for (int i = 0; i < factor; ++i)
                {
                    const double x = buf[i];
                    double wet = 0.0;
                    if (runA) wet += (1.0 - b) * slots[0].process (c, x);
                    if (runB) wet += b * slots[1].process (c, x);
                    wet = blockDc (c, wet);
                    buf[i] = x + m * (wet - x);
                }
                const double y = os[c].down (buf) * go;
                const double thru = delayDry (c, raw);
                ch[c][n] = (float) (by >= 1.0 ? thru : y + by * (thru - y));
            }
            for (auto& s : slots) s.advance (fadeInc);
            dryPos = (dryPos + 1) & (kDrySize - 1);
        }
    }

private:
    // Slot drzi aktivni model i, tokom promjene, prethodni model (pretapanje od 20 ms).
    struct Slot
    {
        FilterVoice voices[2][2];
        int cur = 0;
        double fade = 1.0;

        void init (FilterModel m) noexcept
        {
            for (auto& bank : voices) for (auto& v : bank) v.setModel (m);
            fade = 1.0;
        }
        void reset() noexcept { for (auto& bank : voices) for (auto& v : bank) v.reset(); fade = 1.0; }
        void request (FilterModel m) noexcept
        {
            if (fade < 1.0 || voices[cur][0].getModel() == m) return;
            cur ^= 1;
            for (auto& v : voices[cur]) v.setModel (m);
            fade = 0.0;
        }
        void setParams (const FilterParams& fp, double osr) noexcept
        {
            for (auto& v : voices[cur]) v.setParams (fp, osr);
            if (fade < 1.0) for (auto& v : voices[cur ^ 1]) v.setParams (fp, osr);
        }
        double process (int c, double x) noexcept
        {
            const double y = voices[cur][c].process (x);
            return fade >= 1.0 ? y : fade * y + (1.0 - fade) * voices[cur ^ 1][c].process (x);
        }
        void advance (double inc) noexcept { if (fade < 1.0) fade = std::min (1.0, fade + inc); }
    };

    void setTargets() noexcept
    {
        cutoff.setTarget (std::log2 (std::clamp (p.cutoffHz, 10.0, 22000.0)));
        res.setTarget (std::clamp (p.resonance, 0.0, 1.0));
        drive.setTarget (dbToGain (std::clamp (p.driveDb, 0.0, 36.0)));
        resp.setTarget (p.response);
        blend.setTarget (std::clamp (p.blend, 0.0, 1.0));
        in.setTarget (dbToGain (p.inputDb));
        out.setTarget (dbToGain (p.outputDb));
        mix.setTarget (std::clamp (p.mix, 0.0, 1.0));
        byp.setTarget (p.bypass ? 1.0 : 0.0);
    }

    // Nagib i oversampling mijenjaju strukturu, pa se izlaz kratko utisa prije promjene.
    void updateDiscreteChanges() noexcept
    {
        const bool pending = slope != p.slope || stages != p.oversamplingStages;
        if (! pending) { duck = std::min (1.0, duck + 4.0 * fadeInc); return; }
        duck = std::max (0.0, duck - 4.0 * fadeInc);
        if (duck > 0.0) return;
        slope = p.slope;
        if (stages != p.oversamplingStages)
        {
            stages = p.oversamplingStages;
            for (auto& o : os) { o.setStages (stages); o.reset(); }
            for (auto& s : slots) s.reset();
            updateDc();
        }
    }

    // Bypass kasni isto koliko i obrada, pa ukljucivanje ne pomjera fazu.
    double delayDry (int c, double x) noexcept
    {
        dry[c][dryPos] = x;
        return dry[c][(dryPos - latency[stages] + kDrySize) & (kDrySize - 1)];
    }

    struct Dc { double x1 = 0, y1 = 0; };
    void updateDc() noexcept { dcR = std::exp (-2.0 * kPi * 3.0 / (sr * os[0].factor())); }
    double blockDc (int c, double x) noexcept
    {
        auto& d = dc[c];
        const double y = x - d.x1 + dcR * d.y1;
        d.x1 = x; d.y1 = std::abs (y) < 1.0e-30 ? 0.0 : y;
        return y;
    }

    EngineParams p;
    double sr = 48000.0, fadeInc = 0.001, duck = 1.0, dcR = 0.9999;
    Slope slope = Slope::dB24;
    int stages = 2;
    static constexpr int kDrySize = 64;
    double dry[2][kDrySize] {};
    int dryPos = 0, latency[4] {};
    bool slotBActive = false;
    Smoother cutoff, res, drive, resp, blend, in, out, mix, byp;
    Slot slots[2];
    Oversampler os[2];
    Dc dc[2];
};
}
