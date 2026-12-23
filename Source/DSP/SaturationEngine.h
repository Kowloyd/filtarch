#pragma once
// Zavrsna nelinearna obrada. Radi unutar oversamplinga.
#include "FastMath.h"

namespace fa::dsp
{
// Redoslijed je dio formata sesije.
enum class SaturationType { Off, Soft, Clip, Tube, Diode, Fold };

struct SaturationParams
{
    SaturationType type = SaturationType::Off;
    double driveDb = 12.0;
    double character = 0.0;      // 0..1: asimetrija (parni harmonici); kod Fold broj prelamanja
    double tone = 0.0;           // -1..1: nagib oko 800 Hz, +/-9 dB
    double mix = 1.0;
    double outputDb = 0.0;
};

// Prenosna funkcija. Koristi je i interfejs za crtez krive.
inline double saturationCurve (SaturationType type, double x, double character) noexcept
{
    const auto shape = [type] (double v) noexcept
    {
        const double m = std::abs (v);
        switch (type)
        {
            case SaturationType::Soft:  return fastTanh (v);
            case SaturationType::Clip:                       // linearno do 0.7, zatim kratko koljeno do 1
            {
                if (m <= 0.7) return v;
                const double t = std::min (m - 0.7, 0.6);
                return std::copysign (0.7 + t - t * t / 1.2, v);
            }
            case SaturationType::Tube:  return v >= 0.0 ? 1.0 - std::exp (-v) : fastTanh (v);
            case SaturationType::Diode: return std::copysign (std::log1p (3.0 * m) / 3.0, v);
            case SaturationType::Fold:  return std::sin (1.2 * v);
            case SaturationType::Off:
            default:                    return v;
        }
    };
    if (type == SaturationType::Fold) return shape (x * (1.0 + 2.0 * character));
    const double bias = 0.7 * character;
    return shape (x + bias) - shape (bias);
}

class SaturationStage
{
public:
    void reset() noexcept { low = 0.0; }

    struct Coeffs
    {
        SaturationType type = SaturationType::Off;
        double drive = 1.0, level = 1.0, character = 0.0, lowGain = 1.0, highGain = 1.0, split = 0.01, mix = 0.0;

        void setLevels (double driveDb, double tone, double outputDb, double sampleRate) noexcept
        {
            drive = dbToGain (driveDb);
            level = std::pow (drive, -0.4) * dbToGain (outputDb);
            lowGain = dbToGain (-9.0 * tone); highGain = dbToGain (9.0 * tone);
            split = 1.0 - std::exp (-2.0 * kPi * 800.0 / sampleRate);
        }
    };

    double process (const Coeffs& c, double x) noexcept
    {
        if (c.type == SaturationType::Off) return x;
        const double y = saturationCurve (c.type, c.drive * x, c.character);
        low += c.split * (y - low);
        const double wet = c.level * (c.lowGain * low + c.highGain * (y - low));
        return x + c.mix * (wet - x);
    }

private:
    double low = 0.0;
};
}
