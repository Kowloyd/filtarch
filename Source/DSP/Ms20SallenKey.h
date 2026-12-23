#pragma once
// Naponski upravljan Sallen-Key po uzoru na MS-20, sa ogranicavanjem u pozitivnoj petlji.
//   d(v1 - K*clip(y) - u1)/dt = wc * tanh(u0 - v1)
//   d(y - u2)/dt              = wc * tanh(v1 - y)
// Linearno: Y = (u0 + s*u1 + s(1+s)*u2) / (s^2 + (2-K)s + 1)
// Tip odziva odredjuje gdje ulazni signal ulazi u kolo:
//   LP: u0        BP: u1        HP: u2 (6 dB/okt, kao original)        Notch: u0 - u1 + u2
#include "FastMath.h"
#include "FilterTypes.h"

namespace fa::dsp
{
class Ms20SallenKey
{
public:
    void reset() noexcept { q1 = q2 = v1 = y = 0.0; }

    void setParams (const FilterParams& p, double sampleRate) noexcept
    {
        K = kMaxK * p.resonance;
        g = std::tan (kPi * std::min (p.cutoffHz, 0.45 * sampleRate) / sampleRate);
        g = std::min (g, 0.9 / (kMaxK - 1.0));   // jamci jednoznacno rjesenje implicitne jednacine
        w = p.response;
        inGain  = kScale * p.drive;
        outGain = driveComp (p.levelDrive()) / kScale;
    }

    double process (double in) noexcept
    {
        const double x = in * inGain;
        const double u0 = x * (w.lp + w.notch);
        const double u1 = x * (2.0 * w.bp - w.notch);
        const double u2 = x * (w.hp + w.notch);
        converged = false;

        for (int it = 0; it < 16; ++it)
        {
            const double c = fastTanh (y / kClip), dc = 1.0 - c * c;
            const double t1 = fastTanh (u0 - v1), d1 = 1.0 - t1 * t1;
            const double t2 = fastTanh (v1 - y),  d2 = 1.0 - t2 * t2;
            const double F1 = v1 - K * kClip * c - u1 - q1 - g * t1;
            const double F2 = y - u2 - q2 - g * t2;
            const double a = 1.0 + g * d1, b = -K * dc, e = -g * d2, f = 1.0 + g * d2;
            const double det = a * f - b * e;
            const double dv = std::clamp ((-F1 * f + b * F2) / det, -2.0, 2.0);
            const double dy = std::clamp ((-a * F2 + e * F1) / det, -2.0, 2.0);
            v1 += dv; y += dy;
            if (std::max (std::abs (dv), std::abs (dy)) < 1.0e-7) { converged = true; break; }
        }

        const double c1 = v1 - K * kClip * fastTanh (y / kClip) - u1;
        const double c2 = y - u2;
        q1 = 2.0 * c1 - q1;
        q2 = 2.0 * c2 - q2;
        return y * outGain;
    }

    bool lastConverged() const noexcept { return converged; }

private:
    static constexpr double kScale = 0.6, kMaxK = 2.2, kClip = 0.35;
    ResponseWeights w;
    DriveCompensation driveComp;
    double g = 0.1, K = 0.0, inGain = 1.0, outGain = 1.0;
    double q1 = 0, q2 = 0, v1 = 0, y = 0;
    bool converged = true;
};
}
