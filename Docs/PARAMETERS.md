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
| `modN_dest` | odredište | 24 odredišta | None (veza 1: Cutoff) | ne |
| `modN_amount` | Amount | ±100 % | 0 % | da |

## Dodato u 0.5.0: sekvencer

| ID | Naziv | Opseg | Početno |
| --- | --- | --- | --- |
| `seq_run`, `seq_sync`, `seq_hold`, `seq_keep` | Run, Sync, Hold, Keep Previous | uklj./isklj. | 0, 1, 0, 1 |
| `seq_reset` | Reset | prelaz na uključeno vraća na prvi korak | isklj. |
| `seq_steps`, `seq_loop_start`, `seq_loop_end` | Steps, Loop Start, Loop End | 1–32 | 16, 1, 32 |
| `seq_rate` | Rate | 0.05–50 koraka u sekundi | 4 |
| `seq_division` | Step Length | kao LFO Division | 1/16 |
| `seq_direction` | Direction | Forward, Reverse, Ping-Pong, Random, Alternate | Forward |
| `seq_transition`, `seq_time` | Transition, Transition Time | Step, Glide, Smooth; 0–100 % koraka | Step, 50 % |
| `seq_swing`, `seq_humanize`, `seq_evolve`, `seq_morph` | Swing, Humanize, Evolve, Pattern Morph | 0–100 % | 0 % |
| `seq_gate`, `seq_probability`, `seq_amount` | Gate, Probability, Amount | 0–100 % | 100 % |
| `seq_<traka>_on`, `seq_<traka>_amount` | uključena traka, količina trake | uklj./isklj., 0–100 % | samo Cutoff, 50 % |

Trake: `cutoff`, `resonance`, `drive`, `response`, `morph`, `mod_depth`, `feedback` (od 0.6.0). Vrijednosti koraka nisu parametri, čuvaju se u stanju plugina.

## Dodato u 0.6.0: feedback, saturacija, limiter

| ID | Naziv | Opseg | Početno |
| --- | --- | --- | --- |
| `fb_mode` | Position | Around filter, After filter | After filter |
| `fb_amount` | Amount | ±100 % | 0 % |
| `fb_frequency` | Frequency | 20 Hz–5 kHz | 110 Hz |
| `fb_tone`, `fb_mix`, `fb_stereo` | Tone, Mix, Stereo | 0–100 % | 70 %, 100 %, 0 % |
| `fb_drive` | Drive | 0–36 dB | 0 dB |
| `sat_type` | Type | Off, Soft, Clip, Tube, Diode, Fold | Off |
| `sat_drive` | Drive | 0–36 dB | 12 dB |
| `sat_character`, `sat_mix` | Character, Mix | 0–100 % | 0 %, 100 % |
| `sat_tone` | Tone | ±100 % | 0 % |
| `sat_output` | Output | ±24 dB | 0 dB |
| `output_limiter` | Limiter | uklj./isklj. | uklj. |

## Dodato u 0.7.0: spektralni procesor

| ID | Naziv | Opseg | Početno | Automatizacija |
| --- | --- | --- | --- | --- |
| `spec_on` | On | uklj./isklj. | isklj. | ne, mijenja latenciju |
| `spec_size` | Resolution | Fast 21 ms, Normal 43 ms, Fine 85 ms | Normal | ne, mijenja latenciju |
| `spec_source` | Input | After filter, Parallel | After filter | da |
| `spec_freeze` | Freeze | uklj./isklj. | isklj. | da |
| `spec_position` | Position | 40 Hz–16 kHz | 1 kHz | da |
| `spec_focus`, `spec_resonance` | Focus, Resonance | 0–100 % | 0 % | da |
| `spec_shift` | Shift | ±2000 Hz | 0 Hz | da |
| `spec_deform` | Deform | ±100 % (oktava) | 0 % | da |
| `spec_mix` | Mix | 0–100 % | 100 % | da |

## Dodato u 0.8.0: stereo, generativno, Randomize

| ID | Naziv | Opseg | Početno | Automatizacija |
| --- | --- | --- | --- | --- |
| `st_mode` | Process | Left and right, Mid only, Side only | Left and right | da |
| `st_width` | Width | 0–200 % | 100 % | da |
| `st_mono_below` | Mono Below | 0 (isklj.)–500 Hz | isklj. | da |
| `lfo1_stereo`, `lfo2_stereo` | LFO L/R | 0–360° | 0° | da |
| `gen_drift`, `gen_evolve` | Drift, Evolve | 0–100 % | 0 % | da |
| `gen_rate` | Drift Rate | 0.01–4 Hz | 0.2 Hz | da |
| `gen_chance`, `gen_limit` | Chance, Limit | 0–100 % | 100 %, 50 % | da |
| `gen_time` | Evolve Time | 10 s–15 min | 60 s | da |
| `gen_<cilj>` | uključen cilj | uklj./isklj. | Cutoff i Resonance | da |
| `rnd_intensity`, `rnd_range`, `rnd_<grupa>` | podešavanja dugmeta Randomize | | 60 %, 25 % | ne |

Ciljevi: `cutoff`, `resonance`, `drive`, `response`, `morph`, `feedback`, `spec_position`, `width`.
Grupe: `filter`, `modulation`, `sequencer`, `feedback`, `saturation`, `spectral`. Zaključani parametri se čuvaju u stanju plugina.

## Dodato u 1.0.0

| ID | Naziv | Opseg | Početno | Automatizacija |
|---|---|---|---|---|
| `key_track` | Key Tracking | 0–100 % | 0 % | da |

Podjele za taktove podrazumijevaju 4/4. Izvori i odredišta nisu automatizabilni, pa se liste mogu širiti bez uticaja na stare projekte.

`Response` zamjenjuje odvojene parametre Filter Type i Morph iz specifikacije.
