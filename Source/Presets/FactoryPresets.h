#pragma once
#include <vector>

namespace fa::presets
{
struct FactoryPreset
{
    const char* category;
    const char* name;
    const char* parameters;      // "id=vrijednost ..."; ostalo je na pocetnoj vrijednosti
    const char* pattern;         // trake obrasca A, ponavljaju se do 32 koraka
};
const std::vector<FactoryPreset>& factoryPresets();
}
