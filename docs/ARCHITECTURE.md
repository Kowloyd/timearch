# TimeArch: arhitektura

## Tok signala
```
IN > input gain > GLOBAL PHYSICA > ROUTING GRAPH > 3 x [ PHYSICA > ENGINE > body lane > DEGRADATION ]
   > RETURN MIXER > BODY GENERATOR > wet width/trim > MASTER FX > dry/wet > output gain > zaštita > OUT
```
Master FX radi na wet signalu ili na cijelom miksu (`FX Scope`).

## Moduli
| Fajl (Source/dsp) | Odgovornost |
|---|---|
| Params | Jedna tabela od 633 parametra: ID, opseg, kriva. Iz nje čitaju DSP, DAW, preseti, morph i GUI |
| ReverbNetwork | Early Body (24 refleksije) + Dense Core (FDN 8) + Long Tail (FDN 16 sa all-pass u petlji) |
| Engines | Analog (Plate, Spring, Chamber, Room), Digital (6 prostora), Experimental; spillover pri promjeni algoritma |
| Granular, Spectral | 64 glasa, bafer 1-10 s; STFT 1024-8192, 75 % preklapanje |
| Physica | Exciter, 24 modalna rezonatora, body, disperzija, dinamika, karakter; Body Generator sa kontrolom 100-500 Hz |
| TimeArchitect | Trake (početak, maksimum, intenzitet, kriva, smoothing), okidači, Time Position, fade |
| Modulation | Rhythmic Motion, 16-step sekvencer, 3 LFO, envelope, random, matrica 16 ruta (`kNumRoutes` = 32 za proširenje) |
| Degradation, MasterFX, Routing | Tape/Digital/Broken/Dust; EQ, kompresor, saturacija (2x oversampling), stereo; graf bez ciklusa |
| TimeArchEngine | Povezuje sve; nema zavisnosti od JUCE-a |

`Source/plugin` je tanak JUCE omotač, `Source/gui` je interfejs. DSP ih ne poznaje.

## Važne odluke
- **Stabilnost**: feedback matrica je ortogonalna, a svi ostali elementi petlje imaju pojačanje <= 1. Granular/spectral > FDN povratna sprega ima limiter i normalizaciju.
- **Freeze**: petlja prelazi na cjelobrojna kašnjenja, pojačanje 1 i nulti ulaz, pa je bez gubitaka.
- **Kontrolni takt**: fiksnih 32 sempla, nezavisno od bafera u DAW-u. Zato je render identičan za svaku veličinu bafera.
- **Vrijeme u TIME ARCHITECT-u** teče od: ulaznog signala (iznad Threshold, poslije Re-Arm tišine), MIDI note, pozicije transporta, ručnog Retrigger-a ili Freeze Capture-a. Transport je deterministički; dok DAW stoji, ponaša se kao Input Onset.
- **Presetu se wet utiša prije promjene** pa vrati; algoritmi se smjenjuju uz spillover.
- **Audio nit**: bez alokacije, mutex-a i fajlova. Parametri i GUI podaci idu kroz atomike.
- **Oporavak**: NaN/Inf u jednoj grani restartuje samo tu granu.
- **AU tip je `aufx`** da bi plugin bio u običnom Logic insert meniju. Logic takvom tipu ne šalje MIDI; za MIDI okidanje promijeni `AU_MAIN_TYPE` u `kAudioUnitType_MusicEffect`.

## Poznata ograničenja
- Spectral dio kasni jedan FFT prozor (npr. 4096 / 48000 = 85 ms). To je dio efekta; dry nema latenciju.
- FFT 8192 opterećuje pojedine blokove više od prosjeka. Na malim baferima izaberi manji FFT.
- Phase vocoder nema phase-locking: jak pitch/shift na bubnjevima razmazuje tranzijente.
- Custom kriva ima jednu kontrolnu tačku (vrijednost na sredini), ne slobodno crtanje.
- Preset Crystal je na dugim, držanim tonovima mnogo glasniji od ostalih; do ispravke smanji Trim na strani Routing.
- Presete je ujednačilo mjerenje RMS-a na test signalu, ne slušanje.

## Provjereno i neprovjereno
Izmjereno na Linux x64 (GCC 13), jedno jezgro build mašine, 48 kHz, blok 128: Plate oko 6 %, sva tri motora oko 23 %, apsolutno sve upaljeno oko 31 % prosječno. Na drugom računaru brojke će biti drugačije.

Windows x64 gradi i testira GitHub Actions (`.github/workflows/build.yml`); stanje je na kartici Actions.

Nije izgrađeno ni pokrenuto: macOS, AU, Logic i drugi DAW-ovi.
