# TIMEARCH

Triple engine reverb (Analog, Digital, Experimental) sa TIME ARCHITECT evolucijom zvuka.
C++20, JUCE 8.0.15, CMake. Isti kod za macOS (AU, VST3, Standalone), Windows i Linux (VST3, Standalone).

![GUI](docs/images/experimental.png)

## Kako dobiti plugin

### Bez instaliranja alata: GitHub Actions
Trenutno se automatski gradi samo **Windows x64**, pri svakom push-u.
1. Otvori karticu **Actions** i posljednji uspješan **Windows build**.
2. Preuzmi `TimeArch-Windows-x64` iz sekcije **Artifacts** (potrebna je prijava na GitHub).
3. Folder `TimeArch.vst3` kopiraj u `C:\Program Files\Common Files\VST3` i skeniraj plugine u DAW-u.

Kod je pisan i za macOS i Linux; ti build-ovi za sada nijesu uključeni u Actions.

### Na svom računaru
Treba: CMake 3.22+, git i kompajler (Xcode / Visual Studio 2022 sa C++ / GCC 11+). JUCE se preuzima sam.

```
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release -DTIMEARCH_COPY_PLUGIN=ON
cmake --build build --config Release --parallel
```
Za Mac univerzalni build (Apple Silicon + Intel) dodaj `"-DCMAKE_OSX_ARCHITECTURES=arm64;x86_64"`.
Linux paketi: `libasound2-dev libjack-jackd2-dev libx11-dev libxext-dev libxrandr-dev libxinerama-dev libxcursor-dev libxcomposite-dev libfreetype6-dev libfontconfig1-dev`.

Gdje se kopira:
- Mac AU: `~/Library/Audio/Plug-Ins/Components`
- Mac VST3: `~/Library/Audio/Plug-Ins/VST3`
- Windows VST3: `C:\Program Files\Common Files\VST3`
- Linux VST3: `~/.vst3`

Plugin nije potpisan Apple sertifikatom. Kopiju preuzetu s interneta macOS može blokirati; tada u Terminalu:
`xattr -dr com.apple.quarantine ~/Library/Audio/Plug-Ins/Components/TimeArch.component`

## Testovi
```
ctest --test-dir build -C Release --output-on-failure
build/dsp_tests bench            # CPU mjerenje na tvojoj mašini (putanja zavisi od generatora)
```

## Korišćenje, ukratko
- **ENGINES** pali motore. **Krem knobovi = Analog, crni = Digital i globalno, antracit = Experimental, crveni = master.**
- **TIMELINE** pali TIME ARCHITECT. Na displeju se crveni kvadratići prevlače (početak i maksimum procesa); klik na ime trake je pali ili gasi.
- **Desni klik na knob** dodjeljuje izvor modulacije. Dvoklik vraća osnovnu vrijednost.
- **Freeze**: Latching (klik pali/gasi), Momentary (dok držiš), Capture (čeka signal, snima zadato vrijeme, pa zamrzne). MIDI note 36/37/38 = Reverb/Granular/Spectral.
- **MORPH**: sačuvaj zvuk u dva ili više slotova, upali Morph, okreći crveni knob. Dok je Morph upaljen, zvuk određuju slotovi, a ne knobovi motora.

Dokumentacija: [arhitektura, odluke i ograničenja](docs/ARCHITECTURE.md), [originalna specifikacija](docs/DEVELOPMENT_PROMPT.md).

## Licenca
JUCE ima sopstvenu licencu (AGPLv3 ili komercijalna). Prije objavljivanja ili prodaje zatvorenog plugina provjeri uslove na juce.com.
`COMPANY_NAME`, `BUNDLE_ID` i kodove proizvođača u `CMakeLists.txt` zamijeni svojima prije objave.
