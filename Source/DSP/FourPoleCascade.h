#pragma once
// Cetiri jednopolna stepena u globalnoj povratnoj petlji: Moog, ARP 4012, ARP 4072 i Roland IR3109.
//
// Tranzistorske ljestve:  dv_i/dt = wc * (tanh(v_{i-1}) - tanh(v_i))
// OTA kaskada:            dv_i/dt = wc *  tanh(v_{i-1} - v_i)
// Ulaz prvog stepena:     v_0 = x - k * fb(v_4)
//
// Trapezna integracija bez kasnjenja u petlji. Sistem 4x4 rjesava se Newtonovim postupkom.
// Jakobijan je donji bidijagonalni uz jedan ugaoni clan, pa jedan korak kosta O(4).
#include "FastMath.h"
#include "FilterTypes.h"

namespace fa::dsp
{
struct CascadeVoicing
{
    bool   transistorLadder;   // true = ljestve, false = OTA kaskada
    double inputScale;         // koliko 0 dBFS ulazi u nelinearnost
    double maxFeedback;        // k pri resonance = 1 (samooscilacija pocinje blizu k = 4)
    double feedbackLimit;      // nivo mekog ogranicenja u petlji; 0 = bez ogranicenja
    double bassCompensation;   // 0 = pad basa kao u ljestvama, 1 = potpuna kompenzacija
    double bandwidthHz;        // gornja granica cutoffa; 0 = bez granice
};

// Vrijednosti su zvucni izbor podesen testovima, a ne mjerenja hardvera. Nizak feedbackLimit drzi
// OTA stepene blizu linearnog rada, pa samooscilacija ostaje blizu podesenog cutoffa.
inline CascadeVoicing voicingFor (FilterModel m) noexcept
{
    switch (m)
    {
        case FilterModel::Arp4012:      return { true,  0.40, 4.35, 0.0, 0.10, 0.0 };
        case FilterModel::Arp4072:      return { false, 0.40, 4.30, 0.28, 0.15, 12000.0 };
        case FilterModel::RolandIr3109: return { false, 0.35, 4.35, 0.20, 0.45, 0.0 };
        case FilterModel::MoogLadder:
        default:                        return { true,  0.60, 4.25, 0.0, 0.0,  0.0 };
    }
}

class FourPoleCascade
{
public:
    void setVoicing (const CascadeVoicing& nv) noexcept { voicing = nv; }
    void reset() noexcept { for (int i = 0; i < 4; ++i) s[i] = v[i] = 0.0; }

    void setParams (const FilterParams& p, double sampleRate) noexcept
    {
        double fc = p.cutoffHz;
        if (voicing.bandwidthHz > 0.0)
        {
            const double r = fc / voicing.bandwidthHz;
            fc /= std::sqrt (std::sqrt (1.0 + r * r * r * r));   // meki prelaz u granicu
        }
        g = std::tan (kPi * std::min (fc, 0.45 * sampleRate) / sampleRate);
        k = voicing.maxFeedback * p.resonance;
        inGain  = voicing.inputScale * p.drive * (1.0 + voicing.bassCompensation * k);
        outGain = driveComp (p.levelDrive()) / voicing.inputScale;
        w = p.response;
        slope = effectiveSlope (FilterModel::MoogLadder, p.slope);
    }

    double process (double in) noexcept
    {
        const double x = in * inGain;
        double v0 = 0.0;
        converged = false;

        for (int it = 0; it < kMaxIterations; ++it)
        {
            double fb, dfb;
            feedback (v[3], fb, dfb);
            v0 = x - k * fb;

            double p = 0.0, q = 0.0;   // d_i = p_i + q_i * d_4
            double P[4], Q[4];

            if (voicing.transistorLadder)
            {
                double tPrev = fastTanh (v0), dPrev = 1.0 - tPrev * tPrev;
                for (int i = 0; i < 4; ++i)
                {
                    const double t = fastTanh (v[i]), d = 1.0 - t * t;
                    const double F = v[i] - s[i] - g * (tPrev - t);
                    const double inv = 1.0 / (1.0 + g * d), b = g * dPrev;
                    if (i == 0) { p = -F * inv; q = -b * k * dfb * inv; }
                    else        { p = (b * p - F) * inv; q = b * q * inv; }
                    P[i] = p; Q[i] = q; tPrev = t; dPrev = d;
                }
            }
            else
            {
                double prev = v0;
                for (int i = 0; i < 4; ++i)
                {
                    const double t = fastTanh (prev - v[i]), d = 1.0 - t * t;
                    const double F = v[i] - s[i] - g * t;
                    const double b = g * d, inv = 1.0 / (1.0 + b);
                    if (i == 0) { p = -F * inv; q = -b * k * dfb * inv; }
                    else        { p = (b * p - F) * inv; q = b * q * inv; }
                    P[i] = p; Q[i] = q; prev = v[i];
                }
            }

            // Q[3] <= 0, pa je nazivnik uvijek >= 1.
            const double d4 = P[3] / (1.0 - Q[3]);
            double maxStep = 0.0;
            for (int i = 0; i < 4; ++i)
            {
                const double step = std::clamp (P[i] + Q[i] * d4, -2.0, 2.0);
                v[i] += step;
                maxStep = std::max (maxStep, std::abs (step));
            }
            if (maxStep < kTolerance) { converged = true; break; }
        }

        double fb, dfb;
        feedback (v[3], fb, dfb);
        v0 = x - k * fb;
        for (int i = 0; i < 4; ++i) s[i] = 2.0 * v[i] - s[i];

        return outGain * tapMix (v0);
    }

    bool lastConverged() const noexcept { return converged; }

private:
    static constexpr int kMaxIterations = 12;
    static constexpr double kTolerance = 1.0e-7;

    void feedback (double y, double& f, double& df) const noexcept
    {
        if (voicing.feedbackLimit <= 0.0) { f = y; df = 1.0; return; }
        const double t = fastTanh (y / voicing.feedbackLimit);
        f = voicing.feedbackLimit * t;
        df = 1.0 - t * t;
    }

    // Svi odzivi su linearne kombinacije izlaza stepena (mijesanje polova).
    double tapMix (double v0) const noexcept
    {
        const double a = v[0], b = v[1], c = v[2], d = v[3];
        double lp, hp, bp;
        switch (slope)
        {
            case Slope::dB12: lp = b; hp = v0 - 2 * a + b;             bp = 2 * (a - b); break;
            case Slope::dB18: lp = c; hp = v0 - 3 * a + 3 * b - c;     bp = 2 * (a - b); break;
            default:          lp = d; hp = v0 - 4 * a + 6 * b - 4 * c + d; bp = 4 * (b - 2 * c + d); break;
        }
        const double notch = v0 - 2 * a + 2 * b;
        return w.lp * lp + w.notch * notch + w.hp * hp + w.bp * bp;
    }

    CascadeVoicing voicing { true, 0.6, 4.25, 0, 0, 0 };
    ResponseWeights w;
    DriveCompensation driveComp;
    Slope slope = Slope::dB24;
    double g = 0.1, k = 0.0, inGain = 1.0, outGain = 1.0;
    double s[4] {}, v[4] {};
    bool converged = true;
};
}
