#pragma once
// Stereo filter: glacanje parametara, modulacija, oversampling, dva filtera (paralelno ili serijski) i mix.
// Ne zavisi od JUCE-a. prepare() alocira i zove se van audio niti; process() ne alocira i ne zakljucava.
#include "FeedbackEngine.h"
#include "FilterVoice.h"
#include "GenerativeEngine.h"
#include "Modulation.h"
#include "Oversampler.h"
#include "SafetyLimiter.h"
#include "SaturationEngine.h"
#include "Sequencer.h"
#include "SpectralProcessor.h"
#include "StereoEngine.h"
#include <atomic>
#include <initializer_list>

namespace fa::dsp
{
// Paralelno: Morph pretapa A u B. Serijski: B dobija izlaz filtera A, a Morph odredjuje koliko se cuje.
enum class FilterRouting { Parallel, Serial };

struct EngineParams
{
    FilterModel modelA = FilterModel::MoogLadder;
    FilterModel modelB = FilterModel::OberheimSem;
    double blend = 0.0;         // 0 = A, 1 = B
    double cutoffHz = 1000.0;
    double keyTrack = 0.0;      // 0..1; 1 = cutoff prati notu tacno, C4 je bez pomaka
    double note = 60.0;
    double resonance = 0.2;     // 0..1
    double driveDb = 0.0;
    FilterRouting routing = FilterRouting::Parallel;
    double offsetB = 0.0;       // polutonovi u odnosu na cutoff
    double responseB = 0.0;
    double response = 0.0;      // 0 LP, 1 Notch, 2 HP, 3 BP
    Slope slope = Slope::dB24;
    double inputDb = 0.0, outputDb = 0.0;
    double mix = 1.0;
    int oversamplingStages = 2; // 1 = 2x, 2 = 4x, 3 = 8x
    bool bypass = false;
    ModulationParams mod;
    SequencerParams seq;
    FeedbackParams feedback;
    SaturationParams saturation;
    SpectralParams spectral;
    StereoParams stereo;
    GenerativeParams generative;
    bool limiter = true;
};

// Vrijednosti za prikaz. Audio nit pise, interfejs cita.
struct EngineTelemetry
{
    std::atomic<float> lfo[2] {}, lfoPhase[2] {}, dest[kNumModDests] {};
    std::atomic<float> limiterGain { 1.0f };
    std::atomic<int> step { -1 };      // korak koji svira, -1 = sekvencer stoji
};

class FilterEngine
{
public:
    void prepare (double sampleRate, const EngineParams& initial)
    {
        sr = sampleRate;
        for (int i = 1; i <= 3; ++i) latency[i] = Oversampler::latencyFor (i);
        for (auto* s : { &cutoff, &keyOffset, &res, &drive, &resp, &blend, &offsetB, &respB, &routing, &fbAmount, &fbFreq, &fbTone, &fbDrive, &fbMix, &fbStereo,
                        &satDrive, &satCharacter, &satTone, &satMix, &satOutput, &specMix, &width, &monoBelow, &in, &out, &mix, &byp }) s->prepare (sr, 8.0);
        fadeInc = 1.0 / (0.020 * sr);
        levelRelease = 1.0 - std::exp (-1.0 / (0.030 * sr));
        p = initial;
        setTargets();
        for (auto* s : { &cutoff, &keyOffset, &res, &drive, &resp, &blend, &offsetB, &respB, &routing, &fbAmount, &fbFreq, &fbTone, &fbDrive, &fbMix, &fbStereo,
                        &satDrive, &satCharacter, &satTone, &satMix, &satOutput, &specMix, &width, &monoBelow, &in, &out, &mix, &byp }) s->snapToTarget();
        for (int slot = 0; slot < 2; ++slot) slots[slot].init (slot == 0 ? p.modelA : p.modelB);
        modulation.prepare (sr, p.mod);
        sequencer.prepare (sr, p.seq);
        limiter.prepare (sr);
        stereoEngine.prepare (sr);
        generative.setParams (p.generative); generative.prepare (sr);
        for (auto& l : loops) l.prepare (sr * Oversampler::kMaxFactor);
        spectral.prepare (sr);
        for (auto* set : { &bypassDelay, &filterDelay, &inputDelay })
            for (auto& d : *set) d.prepare (SpectralProcessor::kMaxSize + 32);
        reset();
    }

    void reset() noexcept
    {
        for (auto& s : slots) s.reset();
        for (auto& l : loops) l.reset();
        for (auto& s : saturators) s.reset();
        limiter.reset();
        stereoEngine.reset();
        stereoMode = p.stereo.mode;
        satType = p.saturation.type; fbMode = p.feedback.mode;
        toneValid = false;
        for (auto& d : bypassDelay) d.reset();
        slope = p.slope; stages = p.oversamplingStages; duck = 1.0;
        resetSpectralPath();
        if (specOn) duck = 0.0; else silence = 0;
        slotBActive = false; previousValid = false; levelLog2[0] = levelLog2[1] = 0.0;
        updateDc();
    }

    int latencySamples (const EngineParams& e) const noexcept
    {
        const double one = latency[std::clamp (e.oversamplingStages, 1, 3)];
        // Spektralni put prolazi kroz oversampling dva puta: prije i poslije FFT-a.
        return e.spectral.on ? (int) std::lround (2.0 * one) + SpectralProcessor::sizeFor (e.spectral.size, sr) : (int) std::lround (one);
    }
    const SpectrumTelemetry& spectrum() const noexcept { return spectral.spectrum(); }

    void setParams (const EngineParams& np) noexcept { p = np; setTargets(); modulation.setParams (p.mod); sequencer.setParams (p.seq); generative.setParams (p.generative); }
    void restartGenerative() noexcept { generative.restart(); }
    void setSequences (const SequenceStore* a, const SequenceStore* b) noexcept { sequencer.setStores (a, b); }
    void restartSequence() noexcept { sequencer.restart(); }
    void setTransport (const Transport& t) noexcept { transport = t; }
    const EngineTelemetry& telemetry() const noexcept { return meters; }

    // Do dva kanala, obrada u mjestu.
    void process (float* const* ch, int numChannels, int numSamples) noexcept
    {
        numChannels = std::min (numChannels, 2);
        double buf[Oversampler::kMaxFactor];
        modulation.beginBlock (transport);
        sequencer.beginBlock (transport);
        generative.beginBlock (transport, numSamples);

        // Dok je Morph moduliran, oba filtera rade stalno; inace bi se B gasio i palio u svakom ciklusu.
        const bool morphModulated = modulation.isUsed (ModDest::Morph) || sequencer.drives (SeqLane::Morph) || drifts (ModDest::Morph);

        for (int n = 0; n < numSamples; ++n)
        {
            slots[0].request (p.modelA);
            slots[1].request (p.modelB);
            updateDiscreteChanges();

            Controls now[2];
            nextControls (now);
            if (! previousValid) { previous[0] = now[0]; previous[1] = now[1]; previousValid = true; }
            const double gi = in.next();
            const double go = out.next() * duck * modGain (ModDest::Output);
            const double m = std::clamp (mix.next() + modulation.sum (ModDest::Mix), 0.0, 1.0), by = byp.next();

            const double serial = now[0].serial;
            const auto anyBlend = [&] (auto&& test) { return test (now[0].blend) || test (now[1].blend) || test (previous[0].blend) || test (previous[1].blend); };
            const bool runB = anyBlend ([] (double v) { return v > 0.0; }) || morphModulated;
            const bool runA = anyBlend ([] (double v) { return v < 1.0; }) || serial > 0.0 || morphModulated;
            if (runB && ! slotBActive) slots[1].reset();
            slotBActive = runB;

            const int factor = os[0].factor();
            const double osr = sr * factor;
            updateFeedbackAndSaturation (osr);
            const bool around = fbMode == FeedbackMode::AroundFilter;
            const double fbLevel = around ? 1.0 : fbMix.current();
            double processed[2] {}, thru[2] {}, side[2] {};
            const double sm = std::clamp (specMix.next() + modulation.sum (ModDest::SpecMix), 0.0, 1.0);

            // Brze promjene (audio-rate modulacija) interpoliraju se za svaki uzorak oversamplinga.
            const bool fast[2] { now[0].differsFrom (previous[0]), now[1].differsFrom (previous[1]) };

            // Mid/Side: kanal 0 postaje sredina, kanal 1 strana. Neobradjeni dio ide samo kroz suhu putanju.
            const bool split = numChannels == 2 && stereoMode != StereoMode::Stereo;
            const double mixes[2] { split && stereoMode == StereoMode::SideOnly ? 0.0 : m, split && stereoMode == StereoMode::MidOnly ? 0.0 : m };
            double raws[2] {};
            for (int c = 0; c < numChannels; ++c) raws[c] = std::isfinite (ch[c][n]) ? (double) ch[c][n] : 0.0;
            const double feeds[2] { split ? 0.5 * (raws[0] + raws[1]) : raws[0], split ? 0.5 * (raws[0] - raws[1]) : raws[1] };

            for (int c = 0; c < numChannels; ++c)
            {
                const double raw = raws[c], feed = feeds[c];
                if (! fast[c]) applyControls (now[c], osr, c, c + 1, runA, runB);
                os[c].up (feed * gi, buf);
                double b = now[c].blend;
                for (int i = 0; i < factor; ++i)
                {
                    if (fast[c])
                    {
                        const Controls step = Controls::lerp (previous[c], now[c], (double) (i + 1) / factor);
                        applyControls (step, osr, c, c + 1, runA, runB);
                        b = step.blend;
                    }
                    const double x = buf[i];
                    const double t = (double) (i + 1) / factor;
                    const double fbGain = loopWas.gain + t * (loopNow.gain - loopWas.gain);
                    const double ret = loopRunning
                        ? loops[c].read (loopCoeffs, loopWas.delay[c] + t * (loopNow.delay[c] - loopWas.delay[c]), fbGain) : 0.0;
                    const double input = around ? x + ret : x;
                    const double a = runA ? slots[0].process (c, input) : 0.0;
                    double wet = a;
                    if (runB) wet += b * (slots[1].process (c, input + serial * (a - input)) - a);

                    if (! around)
                    {
                        const double y = wet + ret;
                        loops[c].write (y);               // pise se i kad je petlja iskljucena, da ne ostane star zvuk
                        wet += fbLevel * (y - wet);
                    }
                    if (around || ! specOn) wet = saturators[c].process (sat, wet);
                    if (around) loops[c].write (wet);
                    if (specOn) { buf[i] = wet; continue; }        // ostatak lanca je iza FFT-a
                    wet = blockDc (c, wet);
                    buf[i] = x + mixes[c] * (wet - x);
                }
                processed[c] = os[c].down (buf);
                if (specOn) { inputOs[c].up (feed * gi, buf); side[c] = inputOs[c].down (buf); }
                thru[c] = bypassDelay[c].process (raw, totalLatency);
            }
            if (specOn) spectralPath (processed, side, numChannels, mixes, sm, around);
            if (split) { const double mid = processed[0], sideways = processed[1]; processed[0] = mid + sideways; processed[1] = mid - sideways; }
            const double wide = std::clamp (width.next() + modulation.sum (ModDest::StereoWidth), 0.0, 2.0), mono = monoBelow.next();
            if (numChannels == 2) stereoEngine.process (processed[0], processed[1], wide, mono);
            for (auto& y : processed) y *= go;

            const double safe = p.limiter ? limiter.gainFor (std::max (std::abs (processed[0]), std::abs (processed[1]))) : 1.0;
            for (int c = 0; c < numChannels; ++c)
            {
                const double y = processed[c] * safe;
                ch[c][n] = (float) (by >= 1.0 ? thru[c] : y + by * (thru[c] - y));
            }
            previous[0] = now[0]; previous[1] = now[1];
            for (auto& s : slots) s.advance (fadeInc);
        }

        for (int i = 0; i < 2; ++i)
        {
            meters.lfo[i].store ((float) modulation.value (i == 0 ? ModSource::Lfo1 : ModSource::Lfo2), std::memory_order_relaxed);
            meters.lfoPhase[i].store ((float) modulation.lfoPhase (i), std::memory_order_relaxed);
        }
        for (int d = 0; d < kNumModDests; ++d)
            meters.dest[d].store ((float) (modulation.sum ((ModDest) d) + sequenced ((ModDest) d)), std::memory_order_relaxed);
        meters.limiterGain.store (p.limiter ? (float) limiter.current() : 1.0f, std::memory_order_relaxed);
        meters.step.store (sequencer.currentStep(), std::memory_order_relaxed);
    }

private:
    // Kontrolne vrijednosti filtera nakon glacanja i modulacije.
    struct Controls
    {
        double cutoff = 10, res = 0, driveLog2 = 0, resp = 0, offset = 0, respB = 0, blend = 0, serial = 0, level = 0;

        bool differsFrom (const Controls& o) const noexcept
        {
            return std::abs (cutoff - o.cutoff) > 2.0e-3 || std::abs (res - o.res) > 1.0e-3
                || std::abs (driveLog2 - o.driveLog2) > 2.0e-3 || std::abs (resp - o.resp) > 1.0e-3
                || std::abs (offset - o.offset) > 2.0e-3 || std::abs (respB - o.respB) > 1.0e-3
                || std::abs (blend - o.blend) > 1.0e-3;
        }
        static Controls lerp (const Controls& a, const Controls& b, double t) noexcept
        {
            const auto l = [t] (double x, double y) { return x + t * (y - x); };
            return { l (a.cutoff, b.cutoff), l (a.res, b.res), l (a.driveLog2, b.driveLog2), l (a.resp, b.resp),
                     l (a.offset, b.offset), l (a.respB, b.respB), l (a.blend, b.blend), l (a.serial, b.serial), l (a.level, b.level) };
        }
    };

    double modGain (ModDest d) const noexcept
    {
        const double db = modulation.sum (d);
        return std::abs (db) > 0.0 ? dbToGain (db) : 1.0;
    }

    // Doprinos sekvencera, u jedinicama odredista.
    double sequenced (ModDest d) const noexcept
    {
        const auto lane = [this, d] (SeqLane l) { return sequencer.value (l) * kModRange[(size_t) d]; };
        if (d == ModDest::Cutoff)    return lane (SeqLane::Cutoff);
        if (d == ModDest::Resonance) return lane (SeqLane::Resonance);
        if (d == ModDest::Drive)     return lane (SeqLane::Drive);
        if (d == ModDest::Response)  return lane (SeqLane::Response);
        if (d == ModDest::Morph)     return lane (SeqLane::Morph);
        if (d == ModDest::FbAmount)  return lane (SeqLane::Feedback);
        return 0.0;
    }

    bool drifts (ModDest d) const noexcept
    {
        const auto& g = p.generative;
        if (g.drift <= 0.0 && g.evolve <= 0.0) return false;
        for (int i = 0; i < kNumGenTargets; ++i) if (kGenTargets[i] == d && g.on[(size_t) i]) return true;
        return false;
    }

    void nextControls (Controls* result) noexcept
    {
        const auto& q = sequencer.next (modulation.sum (ModDest::SeqAmount));
        const auto& s = modulation.next (1.0 + q[(size_t) SeqLane::ModDepth], &generative.next());
        for (auto* k : { &cutoff, &keyOffset, &res, &drive, &resp, &offsetB, &respB, &blend, &routing }) k->next();
        result[0] = controlsFrom (s, 0);
        // Desni kanal se razlikuje samo kad LFO ima stereo pomak.
        if (modulation.isStereo()) result[1] = controlsFrom (modulation.rightSums(), 1);
        else                       { result[1] = result[0]; levelLog2[1] = levelLog2[0]; }
    }

    Controls controlsFrom (const std::array<double, kNumModDests>& s, int channel) noexcept
    {
        constexpr double kOctPerDb = 0.16609640474436813;   // log2 (10) / 20
        const auto m = [this, &s] (ModDest d) { return s[(size_t) d] + sequenced (d); };
        Controls c;
        c.cutoff    = std::clamp (cutoff.current() + keyOffset.current() + m (ModDest::Cutoff), kMinCutoffLog2, kMaxCutoffLog2);
        c.res       = std::clamp (res.current() + m (ModDest::Resonance), 0.0, 1.0);
        c.driveLog2 = std::clamp (drive.current() + m (ModDest::Drive), 0.0, 36.0) * kOctPerDb;
        c.resp      = std::clamp (resp.current() + m (ModDest::Response), 0.0, 3.0);
        c.offset    = (offsetB.current() + m (ModDest::OffsetB)) / 12.0;
        c.respB     = std::clamp (respB.current() + m (ModDest::ResponseB), 0.0, 3.0);
        c.blend     = std::clamp (blend.current() + m (ModDest::Morph), 0.0, 1.0);
        c.serial    = routing.current();

        // Kompenzacija nivoa pada sporo. Kad brza modulacija naglo smanji drive, u filteru je jos
        // glasan signal, pa bi trenutna kompenzacija dala skok od preko 20 dB.
        auto& level = levelLog2[channel];
        level = c.driveLog2 >= level ? c.driveLog2 : level + levelRelease * (c.driveLog2 - level);
        c.level = level;
        return c;
    }

    // Filter -> FFT -> saturacija -> mix. Suhi signal prolazi iste oversampling filtere i isto kasnjenje,
    // pa Mix i Spectral Mix ne prave cesljasti filter.
    void spectralPath (double* y, const double* input, int numChannels, const double* mixes, double sm, bool saturated) noexcept
    {
        if (spectral.frameDue())
        {
            specNow = p.spectral;
            specNow.positionHz = std::clamp (p.spectral.positionHz * std::exp2 (modulation.sum (ModDest::SpecPosition)), 20.0, 20000.0);
            specNow.shiftHz += modulation.sum (ModDest::SpecShift);
            specNow.deform = std::clamp (p.spectral.deform + modulation.sum (ModDest::SpecDeform), -1.0, 1.0);
            specNow.resonance = std::clamp (p.spectral.resonance + modulation.sum (ModDest::SpecResonance), 0.0, 1.0);
        }
        const double* const source = p.spectral.source == SpectralSource::Parallel ? input : y;
        const double feed[2] { source[0], numChannels > 1 ? source[1] : source[0] };
        double wet[2];
        spectral.process (feed, wet, specNow);

        const int n = spectral.latency(), factor = os[0].factor();
        double a[Oversampler::kMaxFactor], b[Oversampler::kMaxFactor];
        for (int c = 0; c < numChannels; ++c)
        {
            const double straight = filterDelay[c].process (y[c], n);
            postOs[c].up (straight + sm * (wet[c] - straight), a);
            postDryOs[c].up (inputDelay[c].process (input[c], n), b);
            for (int i = 0; i < factor; ++i)
            {
                const double v = blockDc (c, saturated ? a[i] : saturators[c].process (sat, a[i]));
                a[i] = b[i] + mixes[c] * (v - b[i]);
            }
            y[c] = postOs[c].down (a);
        }
    }

    void resetSpectralPath() noexcept
    {
        specOn = p.spectral.on; specSize = p.spectral.size;
        for (auto* set : { &os, &inputOs, &postOs, &postDryOs })
            for (auto& o : *set) { o.setStages (stages); o.reset(); }
        for (auto& d : dc) d = {};
        for (auto& s : saturators) s.reset();
        totalLatency = latencySamples (p);
        silence = 256;                       // dok se smiri prelazni odziv praznih oversampling filtera
        if (! specOn) return;
        spectral.setSize (specSize);
        for (auto& d : filterDelay) d.reset();
        for (auto& d : inputDelay) d.reset();
        specNow = p.spectral;
        silence = spectral.latency() + spectral.latency() / 4;      // tek tada je FFT put pun
    }

    // Jednom po uzorku osnovne frekvencije; kolicina i kasnjenje petlje se zatim interpoliraju.
    void updateFeedbackAndSaturation (double osr) noexcept
    {
        const auto m = [this] (ModDest d) { return modulation.sum (d) + sequenced (d); };
        const double amount = std::clamp (fbAmount.next() + m (ModDest::FbAmount), -1.0, 1.0);
        const double hz = std::clamp (fbFreq.next() + m (ModDest::FbFrequency), 4.0, 13.0);       // log2: 16 Hz..8 kHz
        const double tone = fbTone.next(), drv = fbDrive.next(), spread = fbStereo.next();
        fbMix.next();

        const bool wasRunning = loopRunning;
        loopRunning = std::abs (amount) > 0.0 || std::abs (loopNow.gain) > 0.0
                   || modulation.isUsed (ModDest::FbAmount) || sequencer.drives (SeqLane::Feedback) || drifts (ModDest::FbAmount);
        loopWas = loopNow;
        if (loopRunning)
        {
            const bool toneChanged = ! toneValid || std::abs (tone - lastTone) > 1.0e-7 || std::abs (drv - lastFbDrive) > 1.0e-6;
            if (toneChanged)
            {
                loopCoeffs.setTone (tone, dbToGain (drv), osr);
                lastTone = tone; lastFbDrive = drv;
            }
            if (toneChanged || std::abs (hz - lastHz) > 1.0e-9 || std::abs (spread - lastSpread) > 1.0e-7)
            {
                lastHz = hz; lastSpread = spread;
                loopNow.delay[0] = loopCoeffs.delayFor (std::exp2 (hz - spread / 12.0));
                loopNow.delay[1] = loopCoeffs.delayFor (std::exp2 (hz + spread / 12.0));
            }
            toneValid = true;
            if (! wasRunning) for (int c = 0; c < 2; ++c) loopWas.delay[c] = loopNow.delay[c];
        }
        loopNow.gain = 1.1 * amount;

        const double sd = std::clamp (satDrive.next() + m (ModDest::SatDrive), 0.0, 36.0);
        const double sc = std::clamp (satCharacter.next() + m (ModDest::SatCharacter), 0.0, 1.0);
        const double st = satTone.next(), so = satOutput.next(), sm = satMix.next();
        sat.type = satType;
        if (satType == SaturationType::Off) return;
        sat.character = sc; sat.mix = sm;
        if (std::abs (sd - lastSat[0]) + std::abs (st - lastSat[1]) + std::abs (so - lastSat[2]) + std::abs (osr - lastSat[3]) > 1.0e-7)
        {
            sat.setLevels (sd, st, so, osr);
            lastSat[0] = sd; lastSat[1] = st; lastSat[2] = so; lastSat[3] = osr;
        }
    }

    void applyControls (const Controls& c, double osr, int first, int end, bool runA, bool runB) noexcept
    {
        FilterParams f;
        f.cutoffHz  = std::exp2 (c.cutoff);
        f.resonance = c.res;
        f.drive     = std::exp2 (c.driveLog2);
        f.driveForLevel = std::exp2 (c.level);
        f.response  = ResponseWeights::fromPosition (c.resp);
        f.slope     = slope;
        if (runA) for (int i = first; i < end; ++i) slots[0].setParams (i, f, osr);
        if (! runB) return;
        f.cutoffHz = std::exp2 (std::clamp (c.cutoff + c.offset, kMinCutoffLog2, kMaxCutoffLog2));
        f.response = ResponseWeights::fromPosition (c.respB);
        for (int i = first; i < end; ++i) slots[1].setParams (i, f, osr);
    }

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
        void setParams (int c, const FilterParams& fp, double osr) noexcept
        {
            voices[cur][c].setParams (fp, osr);
            if (fade < 1.0) voices[cur ^ 1][c].setParams (fp, osr);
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
        cutoff.setTarget (std::clamp (std::log2 (std::max (p.cutoffHz, 1.0)), kMinCutoffLog2, kMaxCutoffLog2));
        res.setTarget (std::clamp (p.resonance, 0.0, 1.0));
        drive.setTarget (std::clamp (p.driveDb, 0.0, 36.0));
        resp.setTarget (p.response);
        blend.setTarget (std::clamp (p.blend, 0.0, 1.0));
        keyOffset.setTarget (std::clamp (p.keyTrack, 0.0, 1.0) * (p.note - 60.0) / 12.0);
        offsetB.setTarget (std::clamp (p.offsetB, -48.0, 48.0));
        respB.setTarget (p.responseB);
        routing.setTarget (p.routing == FilterRouting::Serial ? 1.0 : 0.0);
        const auto& f = p.feedback;
        fbAmount.setTarget (std::clamp (f.amount, -1.0, 1.0));
        fbFreq.setTarget (std::log2 (std::clamp (f.frequencyHz, 16.0, 8192.0)));
        fbTone.setTarget (std::clamp (f.tone, 0.0, 1.0));
        fbDrive.setTarget (std::clamp (f.driveDb, 0.0, 36.0));
        fbMix.setTarget (std::clamp (f.mix, 0.0, 1.0));
        fbStereo.setTarget (std::clamp (f.stereo, 0.0, 1.0));
        const auto& s = p.saturation;
        satDrive.setTarget (std::clamp (s.driveDb, 0.0, 36.0));
        satCharacter.setTarget (std::clamp (s.character, 0.0, 1.0));
        satTone.setTarget (std::clamp (s.tone, -1.0, 1.0));
        satMix.setTarget (std::clamp (s.mix, 0.0, 1.0));
        satOutput.setTarget (std::clamp (s.outputDb, -24.0, 24.0));
        width.setTarget (std::clamp (p.stereo.width, 0.0, 2.0));
        monoBelow.setTarget (std::clamp (p.stereo.monoBelowHz, 0.0, 500.0));
        specMix.setTarget (std::clamp (p.spectral.mix, 0.0, 1.0));
        in.setTarget (dbToGain (p.inputDb));
        out.setTarget (dbToGain (p.outputDb));
        mix.setTarget (std::clamp (p.mix, 0.0, 1.0));
        byp.setTarget (p.bypass ? 1.0 : 0.0);
    }

    // Nagib i oversampling mijenjaju strukturu, pa se izlaz kratko utisa prije promjene.
    void updateDiscreteChanges() noexcept
    {
        const bool pending = slope != p.slope || stages != p.oversamplingStages
                          || satType != p.saturation.type || fbMode != p.feedback.mode || stereoMode != p.stereo.mode
                          || specOn != p.spectral.on || (specOn && specSize != p.spectral.size);
        if (! pending && silence > 0) { --silence; return; }
        if (! pending) { duck = std::min (1.0, duck + 4.0 * fadeInc); return; }
        duck = std::max (0.0, duck - 4.0 * fadeInc);
        if (duck > 0.0) return;
        slope = p.slope;
        satType = p.saturation.type;
        const bool regroup = stereoMode != p.stereo.mode;      // kanali dobijaju drugo znacenje, pa se stanje cisti
        stereoMode = p.stereo.mode;
        if (regroup) { for (auto& s : slots) s.reset(); for (auto& l : loops) l.restart(); }
        if (fbMode != p.feedback.mode || stages != p.oversamplingStages) for (auto& l : loops) l.restart();
        fbMode = p.feedback.mode;
        if (stages != p.oversamplingStages)
        {
            stages = p.oversamplingStages;
            resetSpectralPath();
            for (auto& s : slots) s.reset();
            for (auto& s : saturators) s.reset();
            toneValid = false;        // petlja zavisi od nove frekvencije uzorkovanja
            updateDc();
        }
        else if (specOn != p.spectral.on || (specOn && specSize != p.spectral.size) || regroup) resetSpectralPath();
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
    double latency[4] {};
    int totalLatency = 5, silence = 0;

    // Bypass kasni isto koliko i obrada, pa ukljucivanje ne pomjera fazu.
    using DelayPair = AlignmentDelay[2];
    using OversamplerPair = Oversampler[2];
    DelayPair bypassDelay, filterDelay, inputDelay;
    OversamplerPair inputOs, postOs, postDryOs;
    SpectralProcessor spectral;
    SpectralParams specNow;
    SpectralSize specSize = SpectralSize::Normal;
    bool specOn = false;
    bool slotBActive = false;
    static constexpr double kMinCutoffLog2 = 3.321928094887362, kMaxCutoffLog2 = 14.425215903299383;   // 10 Hz, 22 kHz
    Controls previous[2];
    bool previousValid = false;
    double levelLog2[2] {}, levelRelease = 0.001;
    ModulationEngine modulation;
    Sequencer sequencer;
    Transport transport;
    EngineTelemetry meters;

    struct LoopMotion { double gain = 0.0, delay[2] { 100.0, 100.0 }; };
    FeedbackLoop loops[2];
    LoopCoeffs loopCoeffs;
    LoopMotion loopWas, loopNow;
    FeedbackMode fbMode = FeedbackMode::AfterFilter;
    bool loopRunning = false, toneValid = false;
    double lastTone = 0.0, lastFbDrive = 0.0, lastHz = 0.0, lastSpread = 0.0;
    SaturationStage saturators[2];
    SaturationStage::Coeffs sat;
    SaturationType satType = SaturationType::Off;
    double lastSat[4] { -1.0, 0.0, 0.0, 0.0 };
    SafetyLimiter limiter;
    Smoother fbAmount, fbFreq, fbTone, fbDrive, fbMix, fbStereo, satDrive, satCharacter, satTone, satMix, satOutput, specMix, width, monoBelow;
    StereoEngine stereoEngine;
    StereoMode stereoMode = StereoMode::Stereo;
    GenerativeEngine generative;
    Smoother cutoff, keyOffset, res, drive, resp, blend, offsetB, respB, routing, in, out, mix, byp;
    Slot slots[2];
    OversamplerPair os;
    Dc dc[2];
};
}
