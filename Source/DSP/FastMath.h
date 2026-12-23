#pragma once
// Matematicke pomocne funkcije. Bez JUCE zavisnosti.
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <initializer_list>

namespace fa::dsp
{
constexpr double kPi = 3.14159265358979323846;

// Pade (7,6) aproksimacija tanh. Greska je ispod 1e-4 na cijelom opsegu, a oko nule zanemarljiva.
inline double fastTanh (double x) noexcept
{
    x = std::clamp (x, -4.97, 4.97);
    const double x2 = x * x;
    const double n = x * (135135.0 + x2 * (17325.0 + x2 * (378.0 + x2)));
    const double d = 135135.0 + x2 * (62370.0 + x2 * (3150.0 + x2 * 28.0));
    return n / d;
}

inline double dbToGain (double db) noexcept { return std::pow (10.0, db * 0.05); }

// Eksponencijalno glacanje parametra (jednopolni filter).
class Smoother
{
public:
    void prepare (double sampleRate, double timeMs) noexcept
    {
        coeff = 1.0 - std::exp (-1.0 / (sampleRate * timeMs * 0.001));
    }
    void setTarget (double t) noexcept { target = t; }
    void snapToTarget() noexcept { value = target; }
    double next() noexcept
    {
        value += coeff * (target - value);
        if (std::abs (target - value) < 1.0e-9) value = target;
        return value;
    }
    double current() const noexcept { return value; }

private:
    double value = 0.0, target = 0.0, coeff = 1.0;
};

// Kompenzacija nivoa za drive. pow se racuna samo kad se drive promijeni.
class DriveCompensation
{
public:
    double operator() (double drive) noexcept
    {
        if (std::abs (drive - last) > 1.0e-9) { last = drive; value = std::pow (drive, -0.65); }
        return value;
    }
private:
    double last = 1.0, value = 1.0;
};

// Vrlo tihi sum (oko -140 dBFS). Pokrece samooscilaciju iz tisine, kao termicki sum u hardveru.
class NoiseSeed
{
public:
    explicit NoiseSeed (std::uint32_t s = 0x1234567u) noexcept : state (s) {}
    double next() noexcept
    {
        state ^= state << 13; state ^= state >> 17; state ^= state << 5;
        return (static_cast<double> (state) / 4294967295.0 - 0.5) * 2.0e-7;
    }
private:
    std::uint32_t state;
};
}
