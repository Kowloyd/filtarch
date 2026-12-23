#pragma once
// Sirina preko Mid/Side i mono bas. Pri 100 % i iskljucenom mono basu signal prolazi netaknut.
#include "FastMath.h"

namespace fa::dsp
{
// MidOnly i SideOnly: obradjuje se samo taj dio, drugi prolazi cist i poravnat.
enum class StereoMode { Stereo, MidOnly, SideOnly };

struct StereoParams
{
    StereoMode mode = StereoMode::Stereo;
    double width = 1.0;           // 0 = mono, 1 = original, 2 = dvostruka strana
    double monoBelowHz = 0.0;     // 0 = iskljuceno; ispod ove frekvencije bas je mono
};

class StereoEngine
{
public:
    void prepare (double sampleRate) noexcept { sr = sampleRate; reset(); }
    void reset() noexcept { a1 = a2 = 0.0; }

    void process (double& left, double& right, double width, double monoHz) noexcept
    {
        const bool bass = monoHz >= 1.0;
        if (! bass) a1 = a2 = 0.0;
        if (! bass && std::abs (width - 1.0) < 1.0e-9) return;

        const double mid = 0.5 * (left + right);
        double side = 0.5 * (left - right);
        if (bass)
        {
            // Dvopolni visokopropusni filter samo na strani.
            const double g = std::tan (kPi * std::min (monoHz, 0.2 * sr) / sr), r = 1.4142135623730951;
            const double hp = (side - (r + g) * a1 - a2) / (1.0 + g * (g + r));
            const double bp = a1 + g * hp, lp = a2 + g * bp;
            a1 = 2.0 * bp - a1; a2 = 2.0 * lp - a2;
            side = hp;
        }
        side *= width;
        left = mid + side; right = mid - side;
    }

private:
    double sr = 48000.0, a1 = 0.0, a2 = 0.0;
};
}
