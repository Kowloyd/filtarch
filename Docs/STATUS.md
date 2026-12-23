# Status funkcija (0.4.0)

## Završeno i testirano (Linux x64)

- 8 modela filtera, kontinuiran LP/Notch/HP/BP odziv za svaki filter posebno
- Dva filtera paralelno ili serijski, sa razmakom B Offset do ±48 polutonova
- Drive unutar filtera, oversampling 2x/4x/8x, mix, bypass
- Dva LFO-a: 8 oblika, 0.01 Hz–2 kHz, Glide, faza, sinhronizacija sa DAW taktom, vezivanje LFO 2 za LFO 1
- Modulaciona matrica: 8 veza, 13 odredišta, količina sa predznakom, skaliranje drugim izvorom
- VST3 u test hostu: zvuk, stanje sesije, mono i stereo, 44.1–192 kHz
- Učitavanje projekata iz 0.3.x bez promjene zvuka
- Interfejs sa prikazom odziva, LFO oblika i živih modulacija

## Napisano, nije testirano

- Izgradnja za Windows i macOS, AU i Standalone
- GitHub Actions (pokreće se samo ručno)
- Rad u stvarnim DAW programima
- Poređenje sa hardverom ili SPICE modelom

## Nije započeto

- Sekvencer
- Feedback modul, poseban saturation modul, spektralni procesor, generativni sistem, stereo modul
- Key tracking, MIDI learn, preseti, Classic i Experimental prikaz

## Odstupanja od specifikacije

- LFO nema posebnu kontrolu Output Level: radila bi isto što i Depth.
- Polaritet veze je predznak količine (Amount).
- Odredišta Spectral Position, Feedback, Stereo Width i Sequencer Amount pojaviće se zajedno sa svojim modulima.
