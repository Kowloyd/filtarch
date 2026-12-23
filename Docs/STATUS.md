# Status funkcija (0.3.0)

## Završeno i testirano (Linux x64)

- 8 modela filtera, uključujući Transistor Ladder i Diode Ladder, LP/Notch/HP/BP morph, morph između dva modela
- Drive unutar filtera, oversampling 2x/4x/8x, mix, bypass
- VST3 učitan u test hostu: zvuk, stanje sesije, mono i stereo, 44.1–192 kHz
- Osnovni interfejs sa stvarnim prikazom odziva

## Napisano, nije testirano

- Izgradnja za Windows i macOS, AU i Standalone
- GitHub Actions
- Rad u stvarnim DAW programima
- Poređenje sa hardverom ili SPICE modelom

## Nije započeto

- Serijski i paralelni raspored dva filtera, key tracking
- LFO, modulaciona matrica, sekvencer
- Feedback modul, poseban saturation modul, spektralni procesor, generativni sistem, stereo modul
- Preseti, Classic i Experimental prikaz, MIDI learn
