#pragma once
// Linearni TPT filter stanja u kaskadi: 12, 24 ili 36 dB/okt. Drive ovdje namjerno nema uticaja.
#include "FastMath.h"
#include "FilterTypes.h"

namespace fa::dsp
{
class CleanStateVariable
{
public:
    void reset() noexcept { for (auto& s : st) s = {}; }

    void setParams (const FilterParams& p, double sampleRate) noexcept
    {
        g = std::tan (kPi * std::min (p.cutoffHz, 0.45 * sampleRate) / sampleRate);
        w = p.response;
        const Slope s = effectiveSlope (FilterModel::CleanDigital, p.slope);
        n = s == Slope::dB36 ? 3 : s == Slope::dB24 ? 2 : 1;
        for (int i = 0; i < n; ++i)   // Butterworthova prigusenja
            R[i] = 2.0 * std::sin (kPi * (2.0 * (n - 1 - i) + 1.0) / (4.0 * n));
        R[n - 1] *= std::pow (0.025 / R[n - 1], p.resonance);
    }

    double process (double x) noexcept
    {
        for (int i = 0; i < n; ++i)
        {
            auto& z = st[i];
            const double hp = (x - (R[i] + g) * z.a - z.b) / (1.0 + g * (g + R[i]));
            const double bp = z.a + g * hp;
            const double lp = z.b + g * bp;
            z.a = 2.0 * bp - z.a;
            z.b = 2.0 * lp - z.b;
            x = w.lp * lp + w.hp * hp + w.notch * (hp + lp) + w.bp * (i == 0 ? kSqrt2 : 1.0) * bp;
        }
        return x;
    }

    bool lastConverged() const noexcept { return true; }

private:
    // Proizvod Butterworthovih prigusenja je sqrt(2), pa jedan faktor daje 0 dB na vrhu BP odziva.
    static constexpr double kSqrt2 = 1.4142135623730951;
    struct S { double a = 0, b = 0; } st[3];
    ResponseWeights w;
    double g = 0.1, R[3] { 1.414, 1.414, 1.414 };
    int n = 2;
};
}
