#pragma once
// 2x / 4x / 8x oversampling polifaznim IIR polupojasnim filterima (kaskade allpass stepena).
// Minimalna latencija; suhi signal prolazi istu putanju, pa mix ne pravi cesljasti filter.
#include "FastMath.h"
#include <array>

namespace fa::dsp
{
template <size_t N>
struct HalfbandCoeffs
{
    std::array<double, N> a {};

    // Elipticki polupojasni dizajn (Valenzuela i Constantinides, 1983).
    // transition: sirina prelaza normalizovana na visu frekvenciju uzorkovanja.
    explicit HalfbandCoeffs (double transition)
    {
        double k = std::tan ((1.0 - 2.0 * transition) * kPi / 4.0);
        k *= k;
        const double kk = std::sqrt (std::sqrt (1.0 - k * k));
        const double e = 0.5 * (1.0 - kk) / (1.0 + kk), e4 = e * e * e * e;
        const double q = e * (1.0 + e4 * (2.0 + e4 * (15.0 + 150.0 * e4)));
        const int order = 2 * (int) N + 1;
        for (int c = 1; c <= (int) N; ++c)
        {
            double num = 0.0, den = 0.5;
            for (int i = 0; i < 12; ++i)
                num += ((i & 1) ? -1.0 : 1.0) * std::pow (q, i * (i + 1)) * std::sin ((2 * i + 1) * c * kPi / order);
            for (int i = 1; i < 12; ++i)
                den += ((i & 1) ? -1.0 : 1.0) * std::pow (q, i * i) * std::cos (2.0 * i * c * kPi / order);
            const double ww = num * std::pow (q, 0.25) / den, w2 = ww * ww;
            const double x = std::sqrt ((1.0 - w2 * k) * (1.0 - w2 / k)) / (1.0 + w2);
            a[(size_t) (c - 1)] = (1.0 - x) / (1.0 + x);
        }
    }
};

template <size_t N>
class HalfbandPair
{
public:
    explicit HalfbandPair (double transition) : co (transition) {}
    void reset() noexcept { up = {}; down = {}; }

    void upsample (double x, double& o0, double& o1) noexcept
    {
        o0 = branch (up, x, 0);
        o1 = branch (up, x, 1);
    }
    double downsample (double i0, double i1) noexcept
    {
        return 0.5 * (branch (down, i1, 0) + branch (down, i0, 1));
    }

private:
    struct State { std::array<double, N> x {}, y {}; };

    double branch (State& s, double in, size_t first) noexcept
    {
        for (size_t i = first; i < N; i += 2)
        {
            const double out = (in - s.y[i]) * co.a[i] + s.x[i];
            s.x[i] = in; s.y[i] = out; in = out;
        }
        return in;
    }
    HalfbandCoeffs<N> co;
    State up, down;
};

class Oversampler
{
public:
    static constexpr int kMaxFactor = 8;
    void reset() noexcept { a.reset(); b.reset(); c.reset(); }
    void setStages (int s) noexcept { stages = std::clamp (s, 1, 3); }
    int factor() const noexcept { return 1 << stages; }

    void up (double x, double* o) noexcept
    {
        double t[4];
        if (stages == 1) { a.upsample (x, o[0], o[1]); return; }
        double p, q;
        a.upsample (x, p, q);
        if (stages == 2) { b.upsample (p, o[0], o[1]); b.upsample (q, o[2], o[3]); return; }
        b.upsample (p, t[0], t[1]); b.upsample (q, t[2], t[3]);
        for (int i = 0; i < 4; ++i) c.upsample (t[i], o[2 * i], o[2 * i + 1]);
    }
    double down (const double* i) noexcept
    {
        if (stages == 1) return a.downsample (i[0], i[1]);
        double t[4];
        const double* src = i;
        if (stages == 3)
        {
            for (int n = 0; n < 4; ++n) t[n] = c.downsample (i[2 * n], i[2 * n + 1]);
            src = t;
        }
        const double p = b.downsample (src[0], src[1]);
        const double q = b.downsample (src[2], src[3]);
        return a.downsample (p, q);
    }

    // Niskofrekventno grupno kasnjenje cijelog puta, u uzorcima osnovne frekvencije.
    // Racuna se teziste impulsnog odziva. Nije za audio nit.
    static double latencyFor (int stageCount)
    {
        Oversampler o; o.setStages (stageCount);
        double buf[kMaxFactor], m0 = 0.0, m1 = 0.0;
        for (int n = 0; n < 2048; ++n)
        {
            o.up (n == 0 ? 1.0 : 0.0, buf);
            const double h = o.down (buf);
            m0 += h; m1 += n * h;
        }
        return m1 / m0;
    }

private:
    HalfbandPair<10> a { 0.04 };
    HalfbandPair<4>  b { 0.24 };
    HalfbandPair<3>  c { 0.36 };
    int stages = 2;
};
}
