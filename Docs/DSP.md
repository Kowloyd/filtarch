# DSP arhitektura

`Source/DSP` ne zavisi od JUCE-a. Obrada ne alocira memoriju, ne zaključava i ne pristupa fajlovima.

## Put signala

Ulaz → pojačanje → oversampling → filteri A i B (paralelno ili serijski) → feedback → saturacija → DC blok → mix → decimacija → izlaz → limiter → bypass

Mix se računa unutar oversamplinga, pa suhi i filtrirani signal imaju istu fazu putanje. Bypass kasni koliko i obrada.

## Modeli

| Datoteka | Modeli | Jednačina |
| --- | --- | --- |
| `FourPoleCascade.h` | Transistor Ladder, Ladder 4012 | dvᵢ/dt = ωc (tanh vᵢ₋₁ − tanh vᵢ) |
| `FourPoleCascade.h` | Cascade 4072, OTA 3109 | dvᵢ/dt = ωc tanh(vᵢ₋₁ − vᵢ) |
| `DiodeLadder.h` | Diode Ladder | dv₂/dt = ωc/2 (tanh(v₁ − v₂) − tanh(v₂ − v₃)), stepeni se međusobno opterećuju |
| `SemStateVariable.h` | State Variable | dva OTA integratora u petlji |
| `Ms20SallenKey.h` | Sallen-Key 20 | pozitivna petlja sa zasićenjem |
| `CleanStateVariable.h` | Clean Digital | linearni TPT filter stanja |

## Odluke

- **Petlja bez kašnjenja.** Trapezna integracija, a nelinearni sistem rješava Newtonov postupak. Tako cutoff ostaje tačan i pri brzoj modulaciji.
- **tanh u svakom stepenu.** Zasićenje samo na ulazu dalo bi drugačije harmonike pri visokom drive-u.
- **Samooscilacija iz tišine.** Analogni modeli dobijaju šum na oko −140 dBFS. Clean Digital ga nema.
- **Oversampling.** IIR polupojasni filteri daju 4 do 5 uzoraka latencije, uz fazni pomak blizu 20 kHz.
- **Nagib zavisi od modela.** MS-20 tip ima LP 12 i HP 6 dB/okt, SEM tip 12 ili 24, kaskade i diodne ljestve 12, 18 ili 24, Clean 12, 24 ili 36.
- **Diode Ladder.** Samooscilacija počinje pri pojačanju petlje 17 (tranzistorske ljestve: 4). Cutoff je skaliran na frekvenciju rezonance, pa bez rezonance filter zvuči znatno tamnije od ostalih na istom podešavanju.
- **LFO je funkcija pozicije.** Dok DAW svira, pozicija se čita iz njegovog takta u svakom bloku. Skok, loop i promjena tempa zato ne mogu pomjeriti LFO, a Random i S&H su ponovljivi.
- **Glide je kriva sa zadatim trajanjem**, a ne kašnjenje parametra. Skokovi uvijek traju najmanje dva uzorka, što smanjuje aliasing na audio brzinama.
- **Audio-rate modulacija.** Matrica se računa za svaki uzorak, a brze promjene se interpoliraju kroz oversampling.
- **Raspon pri 100 %:** cutoff ±5 oktava, drive ±24 dB, B Offset ±48 polutonova, brzina LFO-a ±4 oktave, izlaz ±12 dB, ostalo cijeli opseg.
- **Kompenzacija drive-a pada sporo (30 ms).** Trenutna kompenzacija je pri brzoj modulaciji drive-a davala vrhove do +48 dBFS.
- **Sekvencer je funkcija pozicije**, kao i LFO. Vjerovatnoća, Random smjer, Humanize i Evolve zavise od rednog broja koraka, pa svako renderovanje zvuči isto.
- **Evolve** polako udaljava svaki korak od zadate vrijednosti. Prvi prolaz je identičan originalu, a novi cilj stiže svakih osam prolaza. Obrazac se ne prepisuje, pa ga Reset vraća.
- **Uz Sync sekvencer staje sa transportom.** Bez transporta, na primjer u Standalone verziji, radi slobodno na 120 BPM.
- **Obrazac je niz atomičnih vrijednosti.** Interfejs ga mijenja dok zvuk svira, bez zaključavanja.
- **Feedback ne može pobjeći.** tanh u petlji ograničava povratni signal na ±1.1, pa količina preko praga daje stabilnu samooscilaciju. U petlji je i DC blok.
- **Petlja je podešena.** Kašnjenje se koriguje za fazu filtera u petlji. Izmjereno odstupanje je najviše 8 centi od 55 Hz do 3 kHz, u režimu iza filtera.
- **Petlja nikad ne prolazi kroz FFT**, jer bi se latencija čula kao eho.
- **Spektralni procesor** koristi STFT, sqrt-Hann prozor i preklapanje 75 %. Latencija je jedan prozor plus dva prolaza kroz oversampling. Kad je isključen, ne računa FFT, ne dodaje latenciju i ne mijenja nijedan bit zvuka.
- **Lanac sa uključenim FFT-om:** filter i feedback → FFT → saturacija → mix. Saturacija je zato iza spektralnih promjena. Izuzetak je feedback oko filtera, gdje saturacija ostaje u petlji.
- **Shift** rotira analitički signal, pa je tačan i između binova. Komponente koje bi prešle 0 Hz ili Nyquist se uklanjaju.
- **Deform** pomjera obvojnicu, a ne tonove. **Resonance** ističe umnoške frekvencije Position.
- **Freeze** čuva jačine i brzine faza, uz malo slučajno lutanje da zvuk ne postane kratka petlja.
- **Mid/Side** se kodira prije filtera, a dekodira poslije cijelog lanca. Neobrađeni dio prolazi suhom putanjom sa istom latencijom.
- **Width** množi samo stranu, pa mono zbir ostaje isti pri svakoj širini. Mono Below uklanja stranu ispod zadate frekvencije.
- **Drift i Evolve** su funkcije vremena koje se pri startu transporta uzima iz pozicije u projektu. Renderovanje od istog mjesta zato daje isti pokret, a automatizacija tempa ga ne trza.
- **Randomize** ima uže granice od samih dugmadi: rezonanca do 90 %, feedback do ±80 %, drive do 20 dB. Nivoe, Mix, limiter, oversampling i uključenje FFT-a nikad ne mijenja.
- **Limiter** ima trenutni napad i nema latenciju. Ispod 0 dBFS ne mijenja signal ni za jedan bit. Štiti od naglih vrhova, ali nije zamjena za mastering limiter.

Konstante u `voicingFor` su zvučni izbor. Nisu izmjerene na hardveru.
