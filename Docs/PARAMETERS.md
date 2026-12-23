# Parametri

Izmjena u 0.3.0: Diode Ladder je dodat na kraj liste modela. Sačuvane sesije ostaju ispravne, ali automatizaciju izbora modela snimljenu u 0.2.0 treba ponovo upisati.

ID-ovi i redoslijed izbora su dio formata sesije. Nakon prvog izdanja se ne mijenjaju.

| ID | Naziv | Opseg | Početno | Automatizacija |
| --- | --- | --- | --- | --- |
| `filter_model_a` | Model A | 8 modela | Transistor Ladder | da |
| `filter_model_b` | Model B | 8 modela | State Variable | da |
| `filter_blend` | Model Morph | 0–100 % | 0 % | da |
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

`Response` zamjenjuje odvojene parametre Filter Type i Morph iz specifikacije.
