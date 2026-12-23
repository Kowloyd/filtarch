#pragma once
#include <algorithm>
#include <cmath>

namespace fa::dsp
{
// VAZNO: redoslijed je dio formata preseta i automatizacije. Ne mijenjati nakon prvog izdanja.
enum class FilterModel { MoogLadder, Arp4012, Arp4072, OberheimSem, RolandIr3109, KorgMs20, CleanDigital, DiodeLadder };
constexpr int kNumModels = 8;

enum class Slope { dB12, dB18, dB24, dB36 };

// Odziv je kontinuiran: 0 = LP, 1 = Notch, 2 = HP, 3 = BP.
// Put 0 -> 2 odgovara LP-Notch-HP potenciometru na SEM-u.
struct ResponseWeights
{
    double lp = 1, notch = 0, hp = 0, bp = 0;

    static ResponseWeights fromPosition (double p) noexcept
    {
        p = std::clamp (p, 0.0, 3.0);
        ResponseWeights w;
        w.lp    = std::max (0.0, 1.0 - p);
        w.notch = std::max (0.0, 1.0 - std::abs (p - 1.0));
        w.hp    = std::max (0.0, 1.0 - std::abs (p - 2.0));
        w.bp    = std::max (0.0, p - 2.0);
        return w;
    }
};

struct FilterParams
{
    double cutoffHz = 1000.0;
    double resonance = 0.0;          // 0..1
    double drive = 1.0;              // linearno pojacanje
    double driveForLevel = 0.0;      // drive za kompenzaciju nivoa; 0 = isti kao drive
    ResponseWeights response;
    Slope slope = Slope::dB24;

    double levelDrive() const noexcept { return driveForLevel > 0.0 ? driveForLevel : drive; }
};

// Model podrzava samo nagibe koji odgovaraju njegovoj topologiji; ostali se svode na najblizi nizi.
inline Slope effectiveSlope (FilterModel m, Slope s) noexcept
{
    switch (m)
    {
        case FilterModel::KorgMs20:     return Slope::dB12;
        case FilterModel::OberheimSem:  return s >= Slope::dB24 ? Slope::dB24 : Slope::dB12;
        case FilterModel::CleanDigital: return s == Slope::dB18 ? Slope::dB12 : s;
        default:                        return std::min (s, Slope::dB24);
    }
}
}
