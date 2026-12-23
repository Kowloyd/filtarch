#pragma once
// Kompleksni FFT, radix-2, bez spoljnih biblioteka. Tabele se prave u prepare(), obrada ne alocira.
#include "FastMath.h"
#include <vector>

namespace fa::dsp
{
class Fft
{
public:
    void prepare (int order)
    {
        size = 1 << order;
        cosine.resize ((size_t) size); sine.resize ((size_t) size); reversed.resize ((size_t) size);
        // Za svaki stepen zasebna kompaktna tabela: unutrasnja petlja cita uzastopne elemente.
        for (int half = 1; half < size; half *= 2)
            for (int i = 0; i < half; ++i)
            {
                cosine[(size_t) (half + i)] = (float) std::cos (kPi * i / half);
                sine[(size_t) (half + i)]   = (float) -std::sin (kPi * i / half);
            }
        for (int i = 0; i < size; ++i)
        {
            int r = 0;
            for (int b = 0; b < order; ++b) r |= ((i >> b) & 1) << (order - 1 - b);
            reversed[(size_t) i] = r;
        }
    }
    int getSize() const noexcept { return size; }

    void forward (float* re, float* im) const noexcept { transform (re, im); }
    void inverse (float* re, float* im) const noexcept     // sa skaliranjem 1/N
    {
        transform (im, re);
        const float g = 1.0f / (float) size;
        for (int i = 0; i < size; ++i) { re[i] *= g; im[i] *= g; }
    }

private:
    void transform (float* re, float* im) const noexcept
    {
        for (int i = 0; i < size; ++i)
            if (const int j = reversed[(size_t) i]; j > i) { std::swap (re[i], re[j]); std::swap (im[i], im[j]); }

        for (int half = 1; half < size; half *= 2)
        {
            const float* const c = cosine.data() + half;
            const float* const s = sine.data() + half;
            for (int start = 0; start < size; start += 2 * half)
            {
                float* const ar = re + start; float* const ai = im + start;
                float* const br = ar + half;  float* const bi = ai + half;
                for (int i = 0; i < half; ++i)
                {
                    const float tr = br[i] * c[i] - bi[i] * s[i], ti = br[i] * s[i] + bi[i] * c[i];
                    br[i] = ar[i] - tr; bi[i] = ai[i] - ti;
                    ar[i] += tr;        ai[i] += ti;
                }
            }
        }
    }
    int size = 0;
    std::vector<float> cosine, sine;
    std::vector<int> reversed;
};
}
