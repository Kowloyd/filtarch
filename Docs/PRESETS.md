# Preseti i MIDI

## Traka na vrhu

- `<` i `>` idu na prethodni i sljedeći preset. Klik na ime otvara listu po grupama.
- Zvjezdica pored imena znači da je zvuk mijenjan od učitavanja.
- **Save** snima u učitani korisnički preset. Kod fabričkog traži novo ime, jer su fabrički zaštićeni.
- `...` sadrži Save As, Rename, Delete (u korpu), Import, Export, otvaranje foldera i Init.

Korisnički preseti su `.fapreset` fajlovi:

- Windows: `%APPDATA%\Filter Architect\Presets`
- macOS: `~/Library/Application Support/Filter Architect/Presets`

Preset ne mijenja Bypass, Limiter, Oversampling, podešavanja Randomize, zaključanu dugmad ni MIDI veze.

## MIDI

- Desni klik na dugme, zatim **MIDI Learn**, pa pomjeri kontroler. Na istom mjestu se veza briše.
- **Key Track** pomjera Cutoff prema odsviranoj noti. Na 100 % je praćenje tačno, a C4 ne pravi pomak.
- DAW mora slati MIDI u efekat. AU verzija nema MIDI ulaz, jer bi je Logic tada svrstao u drugu grupu plugina.

## Fabrički preseti

**Classic Analog Filters:** Round Ladder Bass, Open Ladder Lead, 4012 Brass Swell, Dark 4072 Keys, Silky State Lowpass, Notch Between, OTA Chorus Pad, Rubber Diode, Twin Peaks Screamer, Clean Surgical Highpass, Vowel Bandpass, Tight Kick Sub.

**Deep Resonance:** Singing Ladder, Whistle Tracker, Glass Harmonic, Hollow Comb Body, Tuned Resonator D, Minor Third Rings, Diode Throat, Two Bells Apart, Self Playing Filter, Sub Oscillator Kick, Negative Space, Resonant Choir.

**Organic Movement:** Slow Breath, Leaves in Wind, Tidal Ladder, Heartbeat Filter, Swimming Phase, Drunken Notches, Warm Rotor, Creaking Boat, Moth Wings, Undertow, Living Room Tape, Cloud Shadow.

**Rhythmic Sequences:** Sixteenth Gatekeeper, Acid Diagram, Dotted Conversation, Eighth Note Vowels, Swing Shuffle Drive, Pendulum, Random Walk Home, Half Time Dub, Polymeter Seven, Tremolo Machine, Stutter Highpass, Clockwork Comb.

**Experimental Textures:** Liquid Wire, FM Gravel, Ring of Teeth, Broken Radio, Insect Colony, Melting Metal, Scrambled Signal, Paper Shredder, Magnetic Folding, Quantum Notches, Overtone Ladder, Crosswired.

**Spectral Transformations:** Freeze Ready Glow, Down Shifted Ghost, Bell Factory, Barber Pole Drift, Small Giant, Big Dwarf, Harmonic Skeleton, Moving Prism, Shift Ladder Echo, Tuned Rain, Formant Traveller, Crystal Saturator.

**Industrial / Noise:** Sheet Metal Press, Diesel Loop, Angle Grinder, Concrete Mixer, Failing Relay, Furnace Breath, Static Discharge, Riveter, Chain Conveyor, Pressure Valve, Bitter Coil, Warehouse Drums.

**Ambient / Evolving:** Endless Horizon, Fog Bank, Polar Night, Underwater Cathedral, Slow Glacier, Aurora Curtain, Warm Drone Bed, Halo Notches, Dust in Light, Memory of Strings, Deep Space Hum, Morning Mist.

**Generative:** Weather System, Coin Toss Filter, Evolving Sequence, Maybe Rhythm, Self Editing Patch, Two Dice, Wandering Resonator, Mutation Chain, Fractal Pulse, Unstable Orbit, Chance Bells, Garden of Filters.

**Cinematic Sound Design:** Approaching Storm, Trailer Downer, Alien Dialogue, Behind the Wall, Old Telephone, Time Suspended, Hero Impact, Machine Awakening, Hall of Mirrors, Dream Sequence, Submarine Radar, Final Descent.

Izvor je `Tools/factory_presets.txt`, a glasnoća je izmjerena alatom `PresetTool` i upisana u `Tools/factory_trims.txt`. Poslije izmjene pokreni `python3 Tools/make_presets.py`.
