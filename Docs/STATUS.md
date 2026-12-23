# Status funkcija (0.8.0)

## Završeno i testirano (Linux x64)

- Stereo: Width, mono bas, obrada samo sredine ili strane, fazni pomak LFO-a za desni kanal
- Generativno: Drift i Evolve za 8 parametara, sa vjerovatnoćom i granicom
- Randomize: sve ili izabrane grupe, Intensity, Range, zaključavanje dugmadi i Undo
- Spektralni procesor: Position, Focus, Resonance, Shift, Deform, Freeze, Mix, tri rezolucije, iza filtera ili paralelno
- Feedback petlja: oko filtera ili iza njega, podešena visina, Tone, Drive, Mix, Stereo
- Saturacija: Soft, Clip, Tube, Diode i Fold, sa Character, Tone, Mix i Output
- Sigurnosni limiter na izlazu, početno uključen
- Sekvencer: 1–32 koraka, petlja, 5 smjerova, swing, gate, vjerovatnoća, humanize, hold, reset
- 7 traka: Cutoff, Resonance, Drive, Response, A/B Morph, Mod Depth, Feedback
- Prelazi Step, Glide i Smooth, globalno ili po koraku
- Dva obrasca sa Pattern Morph, Randomize, Mutate, Evolve
- Obrasci u projektu i u `.faseq` fajlovima
- Stranica sekvencera u interfejsu
- 8 modela filtera, kontinuiran LP/Notch/HP/BP odziv za svaki filter posebno
- Dva filtera paralelno ili serijski, sa razmakom B Offset do ±48 polutonova
- Drive unutar filtera, oversampling 2x/4x/8x, mix, bypass
- Dva LFO-a: 8 oblika, 0.01 Hz–2 kHz, Glide, faza, sinhronizacija sa DAW taktom, vezivanje LFO 2 za LFO 1
- Modulaciona matrica: 8 veza, 24 odredišta, količina sa predznakom, skaliranje drugim izvorom
- VST3 u test hostu: zvuk, stanje sesije, mono i stereo, 44.1–192 kHz
- Učitavanje projekata iz 0.3.x (sekvencer je u starim projektima isključen) bez promjene zvuka
- Interfejs sa prikazom odziva, LFO oblika i živih modulacija

## Poznata ograničenja

- FFT se računa odjednom, na svakih četvrt prozora. Na 176.4 i 192 kHz jedan blok od 64 uzorka može zato prekoračiti vrijeme, pa je tamo potreban veći bafer: najmanje 512 uzoraka, a za Fine 1024.

## Napisano, nije testirano

- Izgradnja za Windows i macOS, AU i Standalone
- GitHub Actions (pokreće se samo ručno)
- Rad u stvarnim DAW programima
- Poređenje sa hardverom ili SPICE modelom

## Nije započeto

- Key tracking, MIDI learn, preseti, Classic i Experimental prikaz

## Odstupanja od specifikacije

- LFO nema posebnu kontrolu Output Level: radila bi isto što i Depth.
- Polaritet veze je predznak količine (Amount).
- Stereo pomak LFO-a djeluje na odredišta filtera. Feedback, saturacija i spektralni modul koriste vrijednost lijevog kanala.
- Generative nema svoj Random i S&H, jer ih već imaju LFO-i.
- Feedback nema posebnu kontrolu Feedback Modulation: Amount i Frequency su odredišta u matrici.
- Feedback Mix radi samo kad je petlja iza filtera. Oko filtera petlja je dio samog signala.
