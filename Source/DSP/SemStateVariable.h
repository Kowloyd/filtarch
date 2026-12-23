#pragma once
// Dvopolni filter stanja po uzoru na SEM: dva OTA integratora u petlji.
//   hp = x - R*bp - lp;   d(bp)/dt = wc * tanh(hp);   d(lp)/dt = wc * tanh(bp)
// Prigusenje R ostaje pozitivno, pa filter ne samooscilira, kao ni original.
#include "FastMath.h"
#include "FilterTypes.h"

namespace fa::dsp
{
class SemStateVariable
{
public:
    void reset() noexcept { for (auto& st : stages) st = {}; }

    void setParams (const FilterParams& p, double sampleRate) noexcept
    {
        g = std::tan (kPi * std::min (p.cutoffHz, 0.45 * sampleRate) / sampleRate);
        const double res = p.resonance;
        numStages = effectiveSlope (FilterModel::OberheimSem, p.slope) == Slope::dB24 ? 2 : 1;
        const double maxR = numStages == 2 ? 0.765 : 1.414;          // Butterworth pri res = 0
        R[numStages - 1] = maxR * std::pow (kMinDamping / maxR, res); // Q raste eksponencijalno
        if (numStages == 2) R[0] = 1.848;
        w = p.response;
        inGain  = kScale * p.drive;
        outGain = driveComp (p.levelDrive()) / kScale;
    }

    double process (double in) noexcept
    {
        double y = in * inGain;
        for (int i = 0; i < numStages; ++i) y = tick (stages[i], y, R[i], i == 0 ? 1.4142135623730951 : 1.0);
        return y * outGain;
    }

    bool lastConverged() const noexcept { return converged; }

private:
    static constexpr double kScale = 0.35, kMinDamping = 0.07;
    struct State { double s1 = 0, s2 = 0, b = 0, l = 0; };

    double tick (State& z, double x, double r, double bpGain) noexcept
    {
        converged = false;
        for (int it = 0; it < 12; ++it)
        {
            const double t1 = fastTanh (x - r * z.b - z.l), d1 = 1.0 - t1 * t1;
            const double t2 = fastTanh (z.b), d2 = 1.0 - t2 * t2;
            const double F1 = z.b - z.s1 - g * t1, F2 = z.l - z.s2 - g * t2;
            const double a = 1.0 + g * d1 * r, b = g * d1, c = -g * d2;   // [a b; c 1]
            const double det = a - b * c;                                 // uvijek >= 1
            const double db = std::clamp ((-F1 + b * F2) / det, -2.0, 2.0);
            const double dl = std::clamp (-F2 - c * db, -2.0, 2.0);
            z.b += db; z.l += dl;
            if (std::max (std::abs (db), std::abs (dl)) < 1.0e-7) { converged = true; break; }
        }
        z.s1 = 2.0 * z.b - z.s1;
        z.s2 = 2.0 * z.l - z.s2;
        const double hp = x - r * z.b - z.l;
        return w.lp * z.l + w.hp * hp + w.notch * (hp + z.l) + w.bp * bpGain * z.b;
    }

    State stages[2];
    ResponseWeights w;
    DriveCompensation driveComp;
    double g = 0.1, R[2] { 1.414, 1.414 }, inGain = 1.0, outGain = 1.0;
    int numStages = 1;
    bool converged = true;
};
}
