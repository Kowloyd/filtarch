# Parametri

Izmjena u 0.3.0: Diode Ladder je dodat na kraj liste modela. Sačuvane sesije ostaju ispravne, ali automatizaciju izbora modela snimljenu u 0.2.0 treba ponovo upisati.

ID-ovi i redoslijed izbora su dio formata sesije. Nakon prvog izdanja se ne mijenjaju.

| ID | Naziv | Opseg | Početno | Automatizacija |
| --- | --- | --- | --- | --- |
| `filter_model_a` | Model A | 8 modela | Transistor Ladder | da |
| `filter_model_b` | Model B | 8 modela | State Variable | da |
| `filter_blend` | A/B Morph | 0–100 % | 0 % | da |
| `filter_cutoff` | Cutoff | 20 Hz–20 kHz, logaritamski | 1 kHz | da |
| `filter_resonance` | Resonance | 0–100 % | 20 % | da |
| `filter_drive` | Drive | 0–36 dB | 0 dB | da |
| `filter_response` | Response | 0 LP, 1 Notch, 2 HP, 3 BP, kontinuirano | LP | da |
| `filter_slope` | Slope | 12, 18, 24, 36 dB/okt | 24 | da |
| `input_gain` | Input | ±24 dB | 0 dB | da |
| `output_gain` | Output | ±24 dB | 0 dB | da |
| `mix` | Mix | 0–100 % | 100 % | da |
| `quality` | Oversampling | 2x, 4x, 8x | 4x | ne, mijenja latenciju |
| `bypass` | Bypass | uklj./isklj. | isklj. | da |

## Dodato u 0.4.0

| ID | Naziv | Opseg | Početno | Automatizacija |
| --- | --- | --- | --- | --- |
| `filter_routing` | Routing | Parallel, Serial | Parallel | da |
| `filter_b_offset` | B Offset | ±48 polutonova | 0 | da |
| `filter_b_response` | B Response | kao Response | LP | da |
| `lfo1_rate`, `lfo2_rate` | Rate | 0.01 Hz–2 kHz | 1 Hz, 0.2 Hz | da |
| `lfoN_depth`, `lfoN_glide` | Depth, Glide | 0–100 % | 100 %, 0 % | da |
| `lfoN_phase` | Phase | 0–360° | 0° | da |
| `lfoN_shape` | Shape | 8 oblika | Sine | da |
| `lfoN_sync`, `lfoN_unipolar` | Sync, Unipolar | uklj./isklj. | isklj. | da |
| `lfoN_division` | Division | 8 taktova–1/64, D i T | 1/4 | da |
| `lfo2_link` | LFO 2 Link | uklj./isklj. | isklj. | da |
| `modN_source`, `modN_scale` | izvor, skaliranje | Off, LFO 1, LFO 2 | Off (veza 1: LFO 1) | ne |
| `modN_dest` | odredište | 13 odredišta | None (veza 1: Cutoff) | ne |
| `modN_amount` | Amount | ±100 % | 0 % | da |

Podjele za taktove podrazumijevaju 4/4. Izvori i odredišta nisu automatizabilni, pa se liste mogu širiti bez uticaja na stare projekte.

`Response` zamjenjuje odvojene parametre Filter Type i Morph iz specifikacije.
