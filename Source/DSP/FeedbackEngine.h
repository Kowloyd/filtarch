#pragma once
// Podesena povratna petlja: kasnjenje -> ton -> DC blok -> zasicenje -> kolicina.
//
// tanh u petlji ogranicava povratni signal na +/-1.1, pa petlja ne moze pobjeci ni pri kolicini
// preko 100 %. Umjesto toga prelazi u stabilnu samooscilaciju.
#include "FastMath.h"
#include <vector>

namespace fa::dsp
{
// Around: petlja obuhvata filter i saturaciju. After: rezonator iza filtera.
enum class FeedbackMode { AroundFilter, AfterFilter };

struct FeedbackParams
{
    FeedbackMode mode = FeedbackMode::AfterFilter;
    double amount = 0.0;          // -1..1; negativno daje neparne harmonike, oktavu nize
    double frequencyHz = 110.0;
    double tone = 0.7;            // 0 = tamno, 1 = svijetlo
    double driveDb = 0.0;
    double mix = 1.0;             // samo AfterFilter
    double stereo = 0.0;          // razmak visine L i R, do +/-1 polutona
};

// Koeficijenti zajednicki za oba kanala.
struct LoopCoeffs
{
    double lowpass = 1.0, dcPole = 0.999, drive = 1.0, driveComp = 1.0;
    double delay[2] { 100.0, 100.0 };

    void setTone (double tone, double driveGain, double sampleRate) noexcept
    {
        sr = sampleRate;
        lowpass = 1.0 - std::exp (-2.0 * kPi * std::min (300.0 * std::exp2 (6.1 * tone), 0.45 * sr) / sr);
        dcPole  = std::exp (-2.0 * kPi * 8.0 / sr);
        drive = driveGain; driveComp = 1.0 / std::sqrt (driveGain);
    }

    // Filteri u petlji pomjeraju fazu. Kasnjenje se koriguje tacno za toliko, pa je visina tona ispravna.
    double delayFor (double hz) const noexcept
    {
        const double w = 2.0 * kPi * hz / sr, a = 1.0 - lowpass;
        const double lowpassLag = std::atan2 (a * std::sin (w), 1.0 - a * std::cos (w)) / w;
        const double dcLead = (0.5 * (kPi - w) - std::atan2 (dcPole * std::sin (w), 1.0 - dcPole * std::cos (w))) / w;
        return std::max (4.0, sr / hz - lowpassLag + dcLead);
    }

private:
    double sr = 192000.0;
};

class FeedbackLoop
{
public:
    static constexpr double kMinHz = 16.0;

    void prepare (double highestSampleRate)      // alocira; ne zvati iz audio niti
    {
        size_t size = 1024;
        while ((double) size < highestSampleRate / kMinHz + 16.0) size *= 2;
        buffer.assign (size, 0.0);
        mask = size - 1;
        reset();
    }
    void reset() noexcept
    {
        std::fill (buffer.begin(), buffer.end(), 0.0);
        head = 0;
        restart();
    }
    // Prazna petlja bez brisanja memorije, pa je bezbjedno iz audio niti. Novi sadrzaj ulazi postepeno,
    // inace bi se prekid nastao pri promjeni nacina cuo tek nakon jednog kruga.
    void restart() noexcept { low = dcIn = dcOut = 0.0; filled = 0; fadeIn = 0.0; }

    // Povratni signal za trenutni uzorak. Poziva se prije write().
    double read (const LoopCoeffs& c, double delay, double gain) noexcept
    {
        low += c.lowpass * (interpolate (delay) - low);
        dcOut = low - dcIn + c.dcPole * dcOut;
        dcIn = low;
        return gain * c.driveComp * fastTanh (c.drive * dcOut);
    }
    void write (double x) noexcept
    {
        if (fadeIn < 1.0)
        {
            fadeIn = std::min (1.0, fadeIn + 1.0 / 1024.0);
            x *= fadeIn * fadeIn * (3.0 - 2.0 * fadeIn);
        }
        buffer[head & mask] = std::isfinite (x) ? x : 0.0;
        ++head;
        if (filled <= mask) ++filled;
    }

private:
    double interpolate (double delay) const noexcept     // Hermite, 4 tacke
    {
        delay = std::min (delay, (double) mask - 4.0);
        const auto whole = (size_t) delay;
        if (whole + 2 > filled) return 0.0;
        const double t = delay - (double) whole;
        const auto at = [this, whole] (size_t offset) { return buffer[(head - whole - offset) & mask]; };
        const double a = buffer[(head - whole + 1) & mask], b = at (0), c = at (1), d = at (2);
        return b + 0.5 * t * (c - a + t * (2.0 * a - 5.0 * b + 4.0 * c - d + t * (3.0 * (b - c) + d - a)));
    }

    std::vector<double> buffer { std::vector<double> (1024, 0.0) };
    size_t mask = 1023, head = 0, filled = 0;
    double fadeIn = 0.0, low = 0.0, dcIn = 0.0, dcOut = 0.0;
};
}
