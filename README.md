# Filter Architect

Višemodelni filter za muzičku produkciju, C++20 i JUCE 8. Verzija 1.0.0: 120 fabričkih preseta, osam modela filtera, dva filtera paralelno ili serijski, dva LFO-a, modulaciona matrica, sekvencer sa 32 koraka, feedback, saturacija, spektralni procesor, stereo i generativni modul, MIDI Learn, Classic i puni prikaz.

![Interfejs](Docs/interface.png)

![Classic prikaz](Docs/classic.png)

![Sekvencer](Docs/sequencer.png)

![Feedback i saturacija](Docs/drive.png)

![Spektralni procesor](Docs/spectral.png)

![Stereo i generativno](Docs/motion.png)

## Kako do plugina bez instalacije alata

1. Na GitHubu otvori **Actions → Build** i klikni **Run workflow**. Izgradnja se nikad ne pokreće sama.
2. Sačekaj da se završi.
3. Na dnu stranice preuzmi `FilterArchitect-Windows` ili `FilterArchitect-macOS`. U paketu je uputstvo za instalaciju.

Windows paket sadrži VST3 i Standalone. macOS paket sadrži VST3, AU i Standalone za Apple Silicon i Intel.

## Izgradnja na svom računaru

Potrebni su CMake 3.22+, Git i kompajler. JUCE 8.0.12 se preuzima automatski.

**Windows** (Visual Studio 2022, "Desktop development with C++"):

```
cmake -B build -A x64
cmake --build build --config Release
```

**macOS** (Xcode):

```
cmake -B build -G Xcode "-DCMAKE_OSX_ARCHITECTURES=arm64;x86_64"
cmake --build build --config Release
```

**Linux** (spisak paketa je u `.github/workflows/build.yml`):

```
cmake -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build
```

Rezultat je u `build/FilterArchitect_artefacts`. Za lokalni JUCE dodaj `-DFA_JUCE_PATH=putanja`.

## Testovi

```
ctest --test-dir build -C Release --output-on-failure
```

Samo DSP jezgro, bez JUCE-a: dodaj `-DFA_BUILD_PLUGIN=OFF` pri konfiguraciji.

## Dokumentacija

- [DSP arhitektura](Docs/DSP.md)
- [Parametri](Docs/PARAMETERS.md)
- [Preseti i MIDI](Docs/PRESETS.md)
- [Status funkcija](Docs/STATUS.md)

## Licence

Projekat je namijenjen ličnoj upotrebi. JUCE se koristi pod AGPLv3 ili besplatnom Starter licencom. Prije dijeljenja plugina drugima provjeri uslove izabrane licence.
