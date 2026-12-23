# PRAG — polifoni semi-modularni perkusioni sintisajzer

PRAG je VST3 / AU / LV2 / Standalone instrument inspirisan Moog DFAM-om (Drummer From Another Mother), proširen na **5 glasova**, sa trećim oscilatorom, drugim noise generatorom, patch bay-om, LFO-om i efektima.

Ciljne platforme: **macOS** (Apple Silicon M1–M5 nativno arm64 + Intel, universal binary; AU i VST3 — AU je format koji koristi Logic Pro), **Windows 10/11 x64** (VST3) i **Linux x86_64** (VST3, LV2). Status provjere po platformi je u `TESTING_REPORT.md`.

---

## Šta je preuzeto od DFAM-a (1:1 raspored panela)

| DFAM sekcija | U PRAG-u |
|---|---|
| VCO Decay, VCO 1/2 EG Amount (bipolarni), VCO 1/2 Frequency, VCO 1/2 Wave (kvadrat / trougao) | ✔ isto |
| 1-2 FM Amount, Hard Sync, Seq Pitch Mod (VCO 1&2 / Off / VCO 2) | ✔ + izbor smjera FM-a (1>2, 2>1, 1<>2) |
| Mikser: VCO 1 Level, Noise / Ext Level, VCO 2 Level | ✔ + EXT IN (side-chain audio zamjenjuje noise) |
| 4-polni Moog ladder filter LP/HP, Cutoff 20 Hz–20 kHz, Resonance (samooscilacija) | ✔ zero-delay-feedback ladder sa saturacijom |
| VCF Decay, VCF EG Amount (bipolarni), Noise/VCF Mod | ✔ |
| VCA EG Fast/Slow attack, VCA Decay, Volume | ✔ |
| 8-step sekvencer: Pitch + Velocity po koraku, Tempo, Run/Stop, Trigger, Advance | ✔ + 3 moda sata, dužina 1–8, smjer, kvantizacija, swing ON/OFF 0–100 % |
| Patch bay (24 tačke) | ✔ kao 4-slotni patch bay: 14 izvora × 20 destinacija (uključujući audio-rate FM) |

## Šta je dodato

- **Polifonija do 5 glasova** (round-robin; repovi bubnjeva se preklapaju umjesto da se sijeku). Voice Spread daje stereo širinu i blagi detune po glasu.
- **VCO 3**: Sine, Triangle, Saw, Ramp, Square, Pulse (PWM), SuperSaw (7 oscilatora). Prati VCO 1, VCO 2 ili tastaturu; oktava/polustepen/fine; FM iz VCO 1 / VCO 2 / Noise; Sync na VCO 1 ili VCO 2; Ring mod sa VCO 1.
- **NOISE 2**: White, Pink, Brown, Crackle, Metallic (808 metalni klaster), sa svojim filterom (LP/BP/HP), svojom decay envelopom i rutom (kroz VCF ili direktno na izlaz).
- **ON/OFF** za VCO 1, VCO 2, VCO 3, Noise i Noise 2.
- **LFO** (Sine, Triangle, Saw, Square, S&H), slobodan ili sinhronizovan sa DAW-om.
- **Env Mode**: Percussive (kao DFAM) ili Gated (sustain dok držiš tipku — za svirku akorda).
- **MIDI Mode**: Poly Keys (sviraš ga kao polifoni sint), Seq Transpose (tipka transponuje sekvencer), Step Trigger (C1–G1 okidaju korake 1–8 iz piano-rolla).

## Efekti (redoslijed: Distortion → Saturation → Delay)

- **Distortion**: Overdrive, Fuzz, Hard Clip, Wavefold, Bitcrush + Drive, Tone, Bias, Mix, Output.
- **Saturation**: Tube (lampa, parni harmonici), Tape (kompresija, head bump, gubitak visokih, wow & flutter), Lo-Fi (smanjenje sample-rate-a i bita), Vinyl (pucketanje, šum, wow, uži opseg) + Drive, Character, Mix.
- **Delay**: Digital Stereo (čisti ping-pong), Tape Analog (traka sa dvije glave, saturacija u feedbacku, wow/flutter, samooscilacija), Hybrid (prvi eho čist, zatim svaki ponavljanje toplije i difuznije) + Sync/vrijeme, Feedback, Mix, Tone, Width, Mod.

## Tempo i swing

- **CLOCK** ima tri moda:
  - **Host Sync**: sekvencer, delay i LFO prate tempo i poziciju DAW-a.
  - **Internal BPM**: tvoj tempo, 20–300 BPM, preko knoba **BPM** ili dugmeta **TAP** (lupni 2–5 puta u ritmu). Sve radi i kad je DAW zaustavljen.
  - **Free (DFAM)**: originalni DFAM tempo knob (FREE TEMPO), od sporog do audio-rate brzine.
- Tempo displej pokazuje koji tempo je aktivan i odakle dolazi (DAW SYNC / INTERNAL CLOCK / FREE RATE).
- **Ručni unos tempa:** dvoklik na tempo displej → upiši BPM (20–300) → **Enter** potvrđuje, **Esc** odustaje. Nevažeća vrijednost se odbija uz kratku poruku na displeju. Upisan tempo (kao i TAP) prebacuje sat na Internal BPM.
- Podjele: sekvencer 1/1, 1/2, 1/4, 1/4D, 1/4T, 1/8, 1/8D, 1/8T, 1/16, 1/16D, 1/16T, 1/32; LFO i delay imaju isti izbor plus duže vrijednosti.
- **SWING** je ON/OFF dugme, a **SWING %** podešava jačinu od 0 % (ravno) do 100 % (najjači shuffle, 3:1). Radi u svim modovima sata.

## DAW integracija

- Svi parametri (121) su automatizovani i imaju čitljive vrijednosti (Hz, ms, BPM, %).
- **Host Sync**: sekvencer, LFO i delay prate tempo i poziciju transporta (skok na drugu poziciju u projektu = pravi korak).
- **MIDI IN**: note, velocity, pitch bend, mod wheel, aftertouch, CC (sample-accurate).
- **MIDI OUT**: sekvencer šalje note na izabranom kanalu — možeš njime voziti druge instrumente.
- **MIDI Learn**: desni klik na bilo koji knob → *MIDI Learn* → pomjeri kontroler. Mape se čuvaju u projektu. Tačka u boji vrijednosti označava mapiran knob.
- Preseti su vidljivi DAW-u kao programi; stanje (uključujući MIDI learn i veličinu GUI-ja) se čuva u projektu.
- **Latencija: 0 samplova.** HQ režim radi 2x oversampling sa IIR decimacijom (bez look-ahead-a), Eco režim štedi CPU.
- Ext In bus (side-chain) za filtriranje spoljnog zvuka kroz ladder filter.

## Preseti

100 fabričkih preseta u 7 kategorija: *DFAM Classics, Percussion, Sequences, Bass, Leads, Poly Keys, Textures*.
**SAVE** snima tvoj preset u `Documents/PRAG/Presets/*.pragpreset` (XML, lako se dijeli), **DELETE** briše korisnički preset. Strelice listaju preset po preset.

**RANDOM** nasumično mijenja sve parametre zvuka (izlazna jačina, sync i MIDI podešavanja ostaju), uz ograničenja da rezultat ne bude preglasan ili nijem.

## GUI

Retro-industrijski izgled (istočnoevropska elektronska oprema): ofarban čelični panel, slate pločice sa natpisima, crni bakelitni knobovi sa nazubljenim rubom i svijetlom linijom položaja, tamni displeji, krem tasteri i crvene signalne lampice. Paleta je uzeta sa referentne fotografije.

Zaglavlje: **[logo] PRAG** *Percussion machine*. Osnovna veličina je 1776 × 1152 (1.2x prethodne). **ZOOM**: 50, 60, 70, 75, 80, 90, 100, 110, 120, 125, 130, 140, 150 %; skalira se cijeli interfejs vektorski i pamti se u projektu. Dvoklik na knob vraća podrazumijevanu vrijednost, desni klik daje MIDI learn, a prelaz mišem pokazuje puno ime parametra.

---

## Build

Potrebno: CMake ≥ 3.22, C++17 kompajler, git. JUCE 8 se sam preuzima.

```bash
cmake -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --config Release --parallel
```

Gotovi pluginovi su u `build/PRAG_artefacts/Release/` (VST3, AU na macOS-u, LV2 na Linuxu, Standalone).

**Linux** paketi:
```bash
sudo apt install build-essential cmake git libasound2-dev libjack-jackd2-dev libx11-dev libxext-dev \
  libxrandr-dev libxinerama-dev libxcursor-dev libxcomposite-dev libfreetype6-dev libfontconfig1-dev libgl1-mesa-dev libcurl4-openssl-dev
```
**Windows**: Visual Studio 2022 (Desktop C++). **macOS**: Xcode 14+; build je automatski universal (arm64 + x86_64), min. macOS 11.

Instalacija: kopiraj `PRAG.vst3` u
- Windows: `C:\Program Files\Common Files\VST3`
- macOS: `~/Library/Audio/Plug-Ins/VST3` (AU: `~/Library/Audio/Plug-Ins/Components`)
- Linux: `~/.vst3` (LV2: `~/.lv2`)

Nepotpisani macOS build: `xattr -dr com.apple.quarantine PRAG.vst3 PRAG.component`.

**Logic Pro:** kopiraj `PRAG.component` u `~/Library/Audio/Plug-Ins/Components`, pokreni Logic (ili `auval -a` u Terminalu da natjeraš ponovno skeniranje) i PRAG se pojavljuje pod *AU Instruments → PRAG Audio → PRAG*. Ručna provjera: `auval -strict -v aumu Prg1 Prag`.

### Gotovi paketi i release
- Svaki CI krug pravi ZIP paket po platformi (`PRAG-Linux-x86_64.zip`, `PRAG-Windows-x64.zip`, `PRAG-macOS-Universal.zip`) sa pluginovima, Standalone aplikacijom i dokumentacijom. Paketi su u *Actions → krug → Artifacts*.
- **Objava verzije:** `git tag v1.2.1 && git push origin v1.2.1`. Kad sva tri builda prođu, CI napravi GitHub Release sa ta tri paketa.
- **Izbor platforme:** *Run workflow → platforms* (all / windows / linux / macos), ili oznaka u commit poruci: `[windows]`, `[linux]` ili `[macos]` gradi samo tu platformu.
- **macOS runner po izboru:** *Actions → Build and validate PRAG → Run workflow → mac_runner* (`macos-15`, `macos-26` = Apple Silicon, `macos-15-intel` = Intel). Svaki izbor pravi isti universal binary (arm64 + x86_64); na Intel runneru `auval` provjerava x86_64 dio.
- **Potpisivanje i notarizacija (opciono):** dodaj repository secrets `MACOS_SIGN_ID` (npr. "Developer ID Application: Ime (TEAMID)"), `MACOS_CERT_P12` (base64 .p12), `MACOS_CERT_PASSWORD`, a za notarizaciju i `APPLE_ID`, `APPLE_TEAM_ID`, `APPLE_APP_PASSWORD`. Bez njih se ti koraci preskaču.

**GitHub Actions** (`.github/workflows/build.yml`) na svaki push gradi sve tri platforme, pokreće oba testa, provjerava da macOS build sadrži arm64, radi Apple `auval -strict` za AU i `pluginval` (strictness 10) za VST3/AU, i daje gotove pluginove kao artefakte.

### Testovi
- `prag_render_test` — renderuje svih 100 preseta kroz engine (bez JUCE-a), provjerava NaN/nivoe/CPU.
- `-DPRAG_BUILD_PLUGIN_TEST=ON` → `prag_plugin_test` — vozi pravi plugin kao DAW: svih 100 preseta, MIDI learn, MIDI out, čuvanje stanja, korisnički preseti, RANDOM, 44.1 kHz/64 samplova, sample-accurate provjera sinhronizacije (6 tempa, 12 podjela, swing, promjena tempa, stop/start, delay sync), GUI na 50/75/100/125/150 % i unos tempa tastaturom.

### Audio demo
`-DPRAG_BUILD_DEMOS=ON` pravi dva alata koji ne trebaju JUCE:
- `prag_demo_render <folder>` — WAV primjer za svaki od 100 preseta i demo reel.
- `prag_song_render <fajl.wav>` — demo numera "Industrija" (124 BPM, 13 PRAG instanci: bubnjevi, bas, sekvenca, akordi, pad, zvona, lead, teksture).

Pogledaj i `CHANGELOG.md` (sve izmjene) i `TESTING_REPORT.md` (šta je kompajlirano, validirano i testirano, i šta nije).

## Struktura

```
Source/engine/   DSP (čisti C++, bez zavisnosti): ParamDefs, PragDSP, PragFX, PragEngine, FactoryPresets
Source/plugin/   JUCE omotač: PluginProcessor, PluginEditor (GUI), PresetManager
tests/           render_test.cpp, plugin_test.cpp, demo_render.cpp, song_render.cpp
assets/          PRAG logo (original, light version, transparent ink + pearl variants)
```

*DFAM i Moog su zaštitni znakovi Moog Music Inc. PRAG je nezavisan projekat inspirisan arhitekturom DFAM-a i ne koristi Moog-ov kod, grafiku ni logo.*
