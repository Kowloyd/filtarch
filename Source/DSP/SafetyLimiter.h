#pragma once
// Sigurnosni limiter na izlazu: trenutni napad, bez latencije, zajednicki za L i R.
// Ispod praga ne dira signal ni za jedan bit. Nije zamjena za mastering limiter.
#include "FastMath.h"

namespace fa::dsp
{
class SafetyLimiter
{
public:
    static constexpr double kCeiling = 1.0;        // 0 dBFS

    void prepare (double sampleRate) noexcept
    {
        release = 1.0 - std::exp (-1.0 / (0.120 * sampleRate));
        reset();
    }
    void reset() noexcept { gain = 1.0; }

    double gainFor (double peak) noexcept
    {
        if (gain < 1.0) { gain += release * (1.0 - gain); if (gain > 0.99999) gain = 1.0; }
        if (peak * gain > kCeiling) gain = kCeiling / peak;
        return gain;
    }
    double current() const noexcept { return gain; }

private:
    double gain = 1.0, release = 0.001;
};
}
