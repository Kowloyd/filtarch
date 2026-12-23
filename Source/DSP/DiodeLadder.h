#pragma once
// Diodne ljestve: cetiri kondenzatora povezana diodama, bez razdvajanja medju stepenima.
//   dv1/dt = w   * (tanh(v0)      - tanh(v1 - v2))          v0 = x - k * v4
//   dv2/dt = w/2 * (tanh(v1 - v2) - tanh(v2 - v3))
//   dv3/dt = w/2 * (tanh(v2 - v3) - tanh(v3 - v4))
//   dv4/dt = w/2 * (tanh(v3 - v4) - tanh(v4))
// Linearno: v4/v0 = 1 / D(s),  D(s) = 8s^4 + 32s^3 + 40s^2 + 16s + 1
// Faza je 180 stepeni na s = j*w/sqrt(2), gdje je D = -17: samooscilacija pocinje pri k = 17.
// Cutoff je zato skaliran sa sqrt(2), da rezonanca bude na podesenoj frekvenciji.
// Izvedeno iz opste topologije sa jednakim kondenzatorima; nije kopija odredjenog uredjaja.
#include "FastMath.h"
#include "FilterTypes.h"

namespace fa::dsp
{
class DiodeLadder
{
public:
    void reset() noexcept { for (int i = 0; i < 4; ++i) s[i] = v[i] = 0.0; }

    void setParams (const FilterParams& p, double sampleRate) noexcept
    {
        g = 1.4142135623730951 * std::tan (kPi * std::min (p.cutoffHz, 0.45 * sampleRate) / sampleRate);
        k = kMaxFeedback * p.resonance;
        inGain  = kScale * p.drive * (1.0 + kBassCompensation * k);
        outGain = driveComp (p.levelDrive()) / kScale;
        w = p.response;
        slope = effectiveSlope (FilterModel::DiodeLadder, p.slope);
    }

    double process (double in) noexcept
    {
        const double x = in * inGain, h = 0.5 * g;
        converged = false;

        for (int it = 0; it < 16; ++it)
        {
            const double t0 = fastTanh (x - k * v[3]), d0 = 1.0 - t0 * t0;
            const double t1 = fastTanh (v[0] - v[1]),  d1 = 1.0 - t1 * t1;
            const double t2 = fastTanh (v[1] - v[2]),  d2 = 1.0 - t2 * t2;
            const double t3 = fastTanh (v[2] - v[3]),  d3 = 1.0 - t3 * t3;
            const double t4 = fastTanh (v[3]),         d4 = 1.0 - t4 * t4;

            const double F1 = v[0] - s[0] - g * (t0 - t1);
            const double F2 = v[1] - s[1] - h * (t1 - t2);
            const double F3 = v[2] - s[2] - h * (t2 - t3);
            const double F4 = v[3] - s[3] - h * (t3 - t4);

            // Tridijagonalni sistem sa ugaonim clanom: dv_i = p_i + r_i * dv_{i+1} + q_i * dv_4.
            // Svi nazivnici su >= 1.
            const double n1 = 1.0 / (1.0 + g * d1);
            const double p1 = -F1 * n1, r1 = g * d1 * n1, q1 = -g * d0 * k * n1;
            const double a2 = h * d1, n2 = 1.0 / (1.0 + h * (d1 + d2) - a2 * r1);
            const double p2 = (a2 * p1 - F2) * n2, r2 = h * d2 * n2, q2 = a2 * q1 * n2;
            const double a3 = h * d2, n3 = 1.0 / (1.0 + h * (d2 + d3) - a3 * r2);
            const double p3 = (a3 * p2 - F3) * n3, r3 = h * d3 * n3 + a3 * q2 * n3;
            const double a4 = h * d3;

            double e[4];
            e[3] = (a4 * p3 - F4) / (1.0 + h * (d3 + d4) - a4 * r3);
            e[2] = p3 + r3 * e[3];
            e[1] = p2 + r2 * e[2] + q2 * e[3];
            e[0] = p1 + r1 * e[1] + q1 * e[3];

            double maxStep = 0.0;
            for (int i = 0; i < 4; ++i)
            {
                const double step = std::clamp (e[i], -2.0, 2.0);
                v[i] += step;
                maxStep = std::max (maxStep, std::abs (step));
            }
            if (maxStep < 1.0e-7) { converged = true; break; }
        }

        for (int i = 0; i < 4; ++i) s[i] = 2.0 * v[i] - s[i];
        return outGain * tapMix (x - k * v[3]);
    }

    bool lastConverged() const noexcept { return converged; }

private:
    // Rezonanca trazi veliko k, pa bi bez kompenzacije bas pri maksimumu pao preko 25 dB.
    static constexpr double kScale = 0.30, kMaxFeedback = 19.0, kBassCompensation = 0.25;

    // Koeficijenti rjesavaju N(s) = a*D + b*V1 + c*V2 + d*V3 + e*V4 za zeljeni brojnik N(s).
    double tapMix (double u) const noexcept
    {
        const double a = v[0], b = v[1], c = v[2], d = v[3];
        double lp, hp;
        switch (slope)
        {
            case Slope::dB12: lp = b / 3.0; hp = u - 2.0 * a + 3.5 * b - 2.0 * c + 0.5 * d; break;
            case Slope::dB18: lp = c / 2.0; hp = u - 3.5 * a + 11.0 * b - 17.0 * c + 14.0 * d; break;
            default:          lp = d;       hp = u - 4.0 * a + 14.0 * b - 24.0 * c + 21.0 * d; break;
        }
        const double notch = u - 1.5 * a + 0.5 * b + 10.0 * c - 15.5 * d;
        const double bp = 8.5 * b - 34.0 * c + 42.5 * d;
        return w.lp * lp + w.notch * notch + w.hp * hp + w.bp * bp;
    }

    ResponseWeights w;
    DriveCompensation driveComp;
    Slope slope = Slope::dB24;
    double g = 0.1, k = 0.0, inGain = 1.0, outGain = 1.0;
    double s[4] {}, v[4] {};
    bool converged = true;
};
}
