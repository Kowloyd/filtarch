#pragma once
// Jedan kanal jednog izabranog modela. Bez virtuelnih poziva i bez alokacije.
#include "CleanStateVariable.h"
#include "DiodeLadder.h"
#include "FourPoleCascade.h"
#include "Ms20SallenKey.h"
#include "SemStateVariable.h"

namespace fa::dsp
{
class FilterVoice
{
public:
    void setModel (FilterModel m) noexcept
    {
        model = m;
        cascade.setVoicing (voicingFor (m));
        reset();
    }
    FilterModel getModel() const noexcept { return model; }

    void reset() noexcept { cascade.reset(); sem.reset(); ms20.reset(); clean.reset(); diode.reset(); }

    void setParams (const FilterParams& p, double sr) noexcept
    {
        switch (model)
        {
            case FilterModel::OberheimSem:  sem.setParams (p, sr); break;
            case FilterModel::KorgMs20:     ms20.setParams (p, sr); break;
            case FilterModel::CleanDigital: clean.setParams (p, sr); break;
            case FilterModel::DiodeLadder:  diode.setParams (p, sr); break;
            default:                        cascade.setParams (p, sr); break;
        }
    }

    double process (double x) noexcept
    {
        double y;
        switch (model)
        {
            case FilterModel::OberheimSem:  y = sem.process (x + noise.next()); break;
            case FilterModel::KorgMs20:     y = ms20.process (x + noise.next()); break;
            case FilterModel::CleanDigital: y = clean.process (x); break;
            case FilterModel::DiodeLadder:  y = diode.process (x + noise.next()); break;
            default:                        y = cascade.process (x + noise.next()); break;
        }
        if (! std::isfinite (y)) { reset(); y = 0.0; }
        return y;
    }

    bool lastConverged() const noexcept
    {
        switch (model)
        {
            case FilterModel::OberheimSem:  return sem.lastConverged();
            case FilterModel::KorgMs20:     return ms20.lastConverged();
            case FilterModel::CleanDigital: return true;
            case FilterModel::DiodeLadder:  return diode.lastConverged();
            default:                        return cascade.lastConverged();
        }
    }

private:
    FilterModel model = FilterModel::MoogLadder;
    FourPoleCascade cascade;
    SemStateVariable sem;
    Ms20SallenKey ms20;
    CleanStateVariable clean;
    DiodeLadder diode;
    NoiseSeed noise;
};
}
