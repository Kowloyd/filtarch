#pragma once
// STFT procesor: Freeze -> Deform -> Position/Focus -> Resonance -> Shift.
//
// Prozor sqrt-Hann na ulazu i izlazu, preklapanje 75 %. Latencija je tacno jedan prozor.
// Kad je sve neutralno, izlaz je zakasnjeli ulaz. L i R dijele pojacanja i slucajne faze,
// pa stereo slika ostaje na mjestu.
#include "Fft.h"
#include <array>
#include <atomic>

namespace fa::dsp
{
enum class SpectralSize { Fast, Normal, Fine };        // 21, 43 i 85 ms
enum class SpectralSource { AfterFilter, Parallel };   // Parallel: obradjuje ulaz, a Mix ga pretapa sa filterom

struct SpectralParams
{
    bool on = false;
    SpectralSize size = SpectralSize::Normal;
    SpectralSource source = SpectralSource::AfterFilter;
    bool   freeze = false;
    double positionHz = 1000.0;
    double focus = 0.0;          // 0..1: koliko se istice opseg oko Position
    double resonance = 0.0;      // 0..1: harmonijski vrhovi na umnoscima Position
    double shiftHz = 0.0;
    double deform = 0.0;         // -1..1: pomak spektralne obvojnice do +/- oktave
    double mix = 1.0;
};

struct SpectrumTelemetry
{
    static constexpr int kBands = 128;                 // 20 Hz..20 kHz, logaritamski
    std::array<std::atomic<float>, kBands> level {};   // dB
};

class SpectralProcessor
{
public:
    static int sizeFor (SpectralSize s, double sampleRate) noexcept
    {
        const int base = s == SpectralSize::Fast ? 1024 : s == SpectralSize::Normal ? 2048 : 4096;
        return base * (sampleRate > 140000.0 ? 4 : sampleRate > 70000.0 ? 2 : 1);   // trajanje ostaje isto
    }
    static constexpr int kMaxSize = 16384;

    void prepare (double sampleRate)      // alocira
    {
        sr = sampleRate;
        for (int i = 0; i < 3; ++i)
        {
            const int n = sizeFor ((SpectralSize) i, sr);
            int order = 0; while ((1 << order) < n) ++order;
            auto& s = setups[(size_t) i];
            s.fft.prepare (order);
            s.window.resize ((size_t) n);
            for (int k = 0; k < n; ++k) s.window[(size_t) k] = (float) std::sin (kPi * k / n);
            s.octave.resize ((size_t) (n / 2 + 1));
            for (int k = 0; k <= n / 2; ++k) s.octave[(size_t) k] = (float) std::log2 (std::max (0.5, (double) k) * sr / n);
        }
        const auto n = (size_t) sizeFor (SpectralSize::Fine, sr);
        re.assign (n, 0.0f); im.assign (n, 0.0f); gain.assign (n / 2 + 1, 1.0f); sums.assign (n / 2 + 2, 0.0);
        for (auto& c : channels)
        {
            c.input.assign (n, 0.0f); c.output.assign (n, 0.0f);
            for (auto* v : { &c.xr, &c.xi, &c.lastR, &c.lastI, &c.average, &c.frozen, &c.phaseR, &c.phaseI, &c.stepR, &c.stepI, &c.magnitude })
                v->assign (n / 2 + 1, 0.0f);
        }
        std::uint32_t r = 0x2545F491u;
        for (auto& j : jitter)
        {
            r ^= r << 13; r ^= r >> 17; r ^= r << 5;
            const double a = ((double) r / 4294967295.0 - 0.5) * 0.9;
            j = { (float) std::cos (a), (float) std::sin (a) };
        }
        setSize (SpectralSize::Normal);
    }

    // Ne alocira; brise zvuk iz bafera.
    void setSize (SpectralSize s) noexcept
    {
        setup = &setups[(size_t) s];
        size = setup->fft.getSize(); hop = size / 4;
        reset();
    }
    void reset() noexcept
    {
        for (auto& c : channels)
            for (auto* v : { &c.input, &c.output, &c.lastR, &c.lastI, &c.average, &c.frozen })
                std::fill (v->begin(), v->end(), 0.0f);
        cursor = 0; untilFrame = hop; freezeMix = 0.0f; frozenValid = false; shiftPhase = 0.0;
    }
    int latency() const noexcept { return size; }

    // Vrijednosti koje je potrebno osvjeziti samo prije novog okvira.
    bool frameDue() const noexcept { return untilFrame == 1; }

    void process (const double* in, double* out, const SpectralParams& p) noexcept
    {
        for (int c = 0; c < 2; ++c)
        {
            auto& ch = channels[c];
            const auto i = (size_t) cursor;
            out[c] = ch.output[i];
            ch.output[i] = 0.0f;
            ch.input[i] = std::isfinite (in[c]) ? (float) in[c] : 0.0f;
        }
        cursor = (cursor + 1) & (size - 1);
        if (--untilFrame == 0) { untilFrame = hop; frame (p); }
    }

    const SpectrumTelemetry& spectrum() const noexcept { return telemetry; }

private:
    struct Setup { Fft fft; std::vector<float> window, octave; };
    struct Channel
    {
        std::vector<float> input, output;                       // kruzni baferi duzine prozora
        std::vector<float> xr, xi, lastR, lastI, average;       // tekuci i prethodni spektar
        std::vector<float> frozen, phaseR, phaseI, stepR, stepI, magnitude;
    };

    void frame (const SpectralParams& p) noexcept
    {
        const int half = size / 2, mask = size - 1;
        const float* const w = setup->window.data();

        // Dva realna kanala u jednom kompleksnom FFT-u.
        for (int i = 0; i < size; ++i)
        {
            const auto src = (size_t) ((cursor + i) & mask);
            re[(size_t) i] = channels[0].input[src] * w[i];
            im[(size_t) i] = channels[1].input[src] * w[i];
        }
        setup->fft.forward (re.data(), im.data());
        for (int k = 0; k <= half; ++k)
        {
            const auto a = (size_t) k, b = (size_t) ((size - k) & mask);
            channels[0].xr[a] = 0.5f * (re[a] + re[b]); channels[0].xi[a] = 0.5f * (im[a] - im[b]);
            channels[1].xr[a] = 0.5f * (im[a] + im[b]); channels[1].xi[a] = 0.5f * (re[b] - re[a]);
        }

        applyFreeze (p.freeze);
        if (std::abs (p.deform) > 1.0e-4) for (auto& c : channels) deform (c, p.deform);
        if (p.focus > 1.0e-4 || p.resonance > 1.0e-4)
        {
            buildGain (p);
            for (auto& c : channels)
                for (int k = 0; k <= half; ++k) { c.xr[(size_t) k] *= gain[(size_t) k]; c.xi[(size_t) k] *= gain[(size_t) k]; }
        }

        const double shift = std::clamp (p.shiftHz, -0.45 * sr, 0.45 * sr);
        const bool shifting = std::abs (shift) > 1.0e-3 || std::abs (shiftPhase) > 0.0;
        if (shifting) for (int c = 0; c < 2; ++c) synthesizeShifted (channels[c], shift);
        else          synthesizePair();

        if (std::abs (shift) > 1.0e-3) shiftPhase += 2.0 * kPi * std::fmod (shift * hop / sr, 1.0);
        else                           shiftPhase = std::abs (shiftPhase) < 1.0e-3 ? 0.0 : shiftPhase * 0.7;   // povratak na prolaz bez promjene
        shiftPhase = std::remainder (shiftPhase, 2.0 * kPi);
        publish (shift);
    }

    // Zamrznuti spektar cuva jacine i brzine faza iz trenutka hvatanja. Malo slucajno lutanje faze
    // sprecava da staticni okviri zvuce kao kratka petlja.
    void applyFreeze (bool wanted) noexcept
    {
        const int half = size / 2;
        if (wanted && ! frozenValid)
        {
            for (auto& c : channels)
                for (int k = 0; k <= half; ++k)
                {
                    const auto i = (size_t) k;
                    const float mag = std::sqrt (c.xr[i] * c.xr[i] + c.xi[i] * c.xi[i]);
                    c.frozen[i] = std::max (c.average[i], 0.5f * mag) * 1.15f;
                    // korak faze = trenutni / prethodni spektar, sveden na jedinicnu duzinu
                    const float sr2 = c.xr[i] * c.lastR[i] + c.xi[i] * c.lastI[i], si2 = c.xi[i] * c.lastR[i] - c.xr[i] * c.lastI[i];
                    const float len = std::sqrt (sr2 * sr2 + si2 * si2);
                    c.stepR[i] = len > 1.0e-20f ? sr2 / len : 1.0f; c.stepI[i] = len > 1.0e-20f ? si2 / len : 0.0f;
                    c.phaseR[i] = mag > 1.0e-12f ? c.xr[i] / mag : 1.0f; c.phaseI[i] = mag > 1.0e-12f ? c.xi[i] / mag : 0.0f;
                }
            frozenValid = true;
        }
        for (auto& c : channels)
            for (int k = 0; k <= half; ++k)
            {
                const auto i = (size_t) k;
                const float mag = std::sqrt (c.xr[i] * c.xr[i] + c.xi[i] * c.xi[i]);
                c.average[i] += 0.35f * (mag - c.average[i]);
                c.lastR[i] = c.xr[i]; c.lastI[i] = c.xi[i];
            }

        freezeMix = std::clamp (freezeMix + (wanted ? 0.25f : -0.25f), 0.0f, 1.0f);
        if (freezeMix <= 0.0f) { frozenValid = false; return; }

        const auto offset = (size_t) (jitterStart = jitterStart * 1664525u + 1013904223u) >> 7;
        for (auto& c : channels)
            for (int k = 0; k <= half; ++k)
            {
                const auto i = (size_t) k;
                const auto& j = jitter[(offset + i * 7u) & (jitter.size() - 1)];
                const float sR = c.stepR[i] * j[0] - c.stepI[i] * j[1], sI = c.stepR[i] * j[1] + c.stepI[i] * j[0];
                float pr = c.phaseR[i] * sR - c.phaseI[i] * sI, pi = c.phaseR[i] * sI + c.phaseI[i] * sR;
                const float fix = 1.5f - 0.5f * (pr * pr + pi * pi);      // odrzava jedinicnu duzinu
                pr *= fix; pi *= fix;
                c.phaseR[i] = pr; c.phaseI[i] = pi;
                c.xr[i] += freezeMix * (c.frozen[i] * pr - c.xr[i]);
                c.xi[i] += freezeMix * (c.frozen[i] * pi - c.xi[i]);
            }
    }

    // Pomjera obvojnicu (boju), a tonovi ostaju na svojim frekvencijama.
    void deform (Channel& c, double amount) noexcept
    {
        const int half = size / 2;
        sums[0] = 0.0;
        for (int k = 0; k <= half; ++k)
        {
            const auto i = (size_t) k;
            sums[i + 1] = sums[i] + std::sqrt ((double) (c.xr[i] * c.xr[i] + c.xi[i] * c.xi[i]));
        }
        const auto envelope = [this, half] (double bin) noexcept
        {
            const int lo = std::max (0, (int) (bin * 0.86) - 2), hi = std::min (half, (int) (bin * 1.16) + 2);
            return lo > half ? 0.0 : (sums[(size_t) hi + 1] - sums[(size_t) lo]) / (hi - lo + 1);
        };
        const double ratio = std::exp2 (-amount);
        for (int k = 0; k <= half; ++k)
        {
            const double here = envelope (k), wanted = k * ratio > half ? 0.0 : envelope (k * ratio);
            const auto g = (float) std::min (16.0, wanted / (here + 1.0e-9));
            c.xr[(size_t) k] *= g; c.xi[(size_t) k] *= g;
        }
    }

    void buildGain (const SpectralParams& p) noexcept
    {
        const int half = size / 2;
        const double f0 = std::clamp (p.positionHz, 20.0, 0.45 * sr), centre = std::log2 (f0), binHz = sr / size;
        const auto focus = (float) p.focus, res = (float) p.resonance;
        for (int k = 0; k <= half; ++k)
        {
            float db = 0.0f;
            if (focus > 1.0e-4f)
            {
                const float o = (setup->octave[(size_t) k] - (float) centre) / 0.7f;
                db += focus * (6.0f - 42.0f * (1.0f - std::exp (-0.5f * o * o)));
            }
            if (res > 1.0e-4f)
            {
                const double f = k * binHz, n = std::max (1.0, std::round (f / f0));
                const double d = (f - n * f0) / std::max (1.3 * binHz, 0.02 * f);
                db += res * (9.0f - 45.0f * (1.0f - (float) std::exp (-0.5 * d * d)));
            }
            gain[(size_t) k] = std::exp2 (db * 0.166096405f);
        }
    }

    void addOutput (Channel& c, int i, float v) noexcept
    {
        // Zbir kvadrata sqrt-Hann prozora uz preklapanje 75 % je 2.
        c.output[(size_t) ((cursor + i) & (size - 1))] += 0.5f * setup->window[(size_t) i] * v;
    }

    // Bez pomaka frekvencije: oba kanala u jednom inverznom FFT-u.
    void synthesizePair() noexcept
    {
        const auto& a = channels[0]; const auto& b = channels[1];
        const int half = size / 2;
        for (int k = 0; k <= half; ++k)
        {
            const auto i = (size_t) k;
            re[i] = a.xr[i] - b.xi[i]; im[i] = a.xi[i] + b.xr[i];
            if (k > 0 && k < half)
            {
                const auto m = (size_t) (size - k);
                re[m] = a.xr[i] + b.xi[i]; im[m] = b.xr[i] - a.xi[i];
            }
        }
        setup->fft.inverse (re.data(), im.data());
        for (int i = 0; i < size; ++i) { addOutput (channels[0], i, re[(size_t) i]); addOutput (channels[1], i, im[(size_t) i]); }
    }

    // Pomak za isti broj Hz: analiticki signal puta rotacija. Tacan je i izmedju binova.
    // Komponente koje bi presle nulu ili Nyquist se uklanjaju, umjesto da se preslikaju.
    void synthesizeShifted (Channel& c, double shift) noexcept
    {
        const int half = size / 2;
        const double binHz = sr / size, nyquist = 0.5 * sr;
        for (int k = 0; k <= half; ++k)
        {
            const auto i = (size_t) k;
            const double target = k * binHz + shift;
            const float g = target < 0.0 || target >= nyquist ? 0.0f : (k == 0 || k == half) ? 1.0f : 2.0f;
            re[i] = c.xr[i] * g; im[i] = c.xi[i] * g;
        }
        std::fill (re.begin() + half + 1, re.begin() + size, 0.0f);
        std::fill (im.begin() + half + 1, im.begin() + size, 0.0f);
        setup->fft.inverse (re.data(), im.data());

        double cr = std::cos (shiftPhase), ci = std::sin (shiftPhase);
        const double step = 2.0 * kPi * shift / sr, sR = std::cos (step), sI = std::sin (step);
        for (int i = 0; i < size; ++i)
        {
            addOutput (c, i, (float) (re[(size_t) i] * cr - im[(size_t) i] * ci));
            const double t = cr * sR - ci * sI; ci = cr * sI + ci * sR; cr = t;
        }
    }

    void publish (double shift) noexcept        // shift: prikaz je izlaz, a spektar je ovdje jos nepomjeren
    {
        constexpr int kBands = SpectrumTelemetry::kBands;
        const double binHz = sr / size, scale = 4.0 / size;       // sinus pune amplitude je oko 0 dB
        double edge = 20.0;
        for (int b = 0; b < kBands; ++b)
        {
            const double next = 20.0 * std::pow (1000.0, (b + 1.0) / kBands);
            const int lo = std::min (size / 2, (int) std::round ((edge - shift) / binHz)), hi = std::min (size / 2, std::max (lo, (int) ((next - shift) / binHz)));
            float top = 0.0f;
            for (int k = std::max (0, lo); k <= hi; ++k)
                for (const auto& c : channels) top = std::max (top, c.xr[(size_t) k] * c.xr[(size_t) k] + c.xi[(size_t) k] * c.xi[(size_t) k]);
            telemetry.level[(size_t) b].store (10.0f * std::log10 (top * (float) (scale * scale) + 1.0e-12f), std::memory_order_relaxed);
            edge = next;
        }
    }

    double sr = 48000.0;
    std::array<Setup, 3> setups;
    Setup* setup = nullptr;
    Channel channels[2];
    std::vector<float> re, im, gain;
    std::vector<double> sums;
    std::array<std::array<float, 2>, 1024> jitter {};
    std::uint32_t jitterStart = 1;
    int size = 2048, hop = 512, cursor = 0, untilFrame = 512;
    float freezeMix = 0.0f;
    bool frozenValid = false;
    double shiftPhase = 0.0;
    SpectrumTelemetry telemetry;
};

// Kasnjenje cijelog broja uzoraka, za poravnanje sa spektralnim putem.
class AlignmentDelay
{
public:
    void prepare (int longest)        // alocira
    {
        size_t n = 16; while (n < (size_t) longest + 2) n *= 2;
        buffer.assign (n, 0.0); mask = n - 1; head = 0;
    }
    void reset() noexcept { std::fill (buffer.begin(), buffer.end(), 0.0); }
    double process (double x, int delay) noexcept
    {
        buffer[head & mask] = x;
        const double y = buffer[(head - (size_t) delay) & mask];
        ++head;
        return y;
    }
private:
    std::vector<double> buffer { std::vector<double> (16, 0.0) };
    size_t mask = 15, head = 0;
};
}
