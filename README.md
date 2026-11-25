# Bardbarian

An original 8-bar loopable battle cue, **"Iron Oath"**, plus **Bardbarian Orchestra**, a sample-free multitimbral brass and timpani synthesizer (VST3 / AU / Standalone, built with JUCE) that plays it.

```
midi/generate_cue.py                   composes the cue -> midi/Bardbarian_IronOath_Dm_110bpm.mid
Source/Engine/OrchestraEngine.{h,cpp}  synthesis engine (plain C++17, no JUCE)
Source/Plugin/                         JUCE plugin: parameters, presets, UI, built-in MIDI player
Source/Renderer/Main.cpp               bardrender: offline MIDI -> WAV through the same engine
tools/render_demos.sh                  renders the 6 demos (WAV 48k/24 + MP3 320k)
packaging/                             Windows (Inno Setup), macOS (.pkg), Linux (install.sh)
.github/workflows/build-release.yml    CI: build all platforms, validate, render, publish release
```

---

## The cue: "Iron Oath"

| | |
|---|---|
| Tempo / metre | 110 BPM, constant · 4/4 |
| Key | D Dorian (B natural), with B flat for darker colour |
| Length | 8 bars = 32 beats = 15,360 ticks at 480 PPQ (17.4546 s) |
| File | Type 1, 4 named tracks; the tempo, time and key signatures sit at tick 0 of track 1 |

**Harmony** (open 5ths and 4ths, no full triads in the low brass):
`Dm | C | Bb | C | Dm | G (Dorian IV) | Bb → C | A5 (no C#)`

| Track | GM program | Ch | Range used | Role |
|---|---|---|---|---|
| French Horns | 61 French Horn | 1 | D4–D5 | The theme. Bars 1–4 ask a question (D–A leap, a quarter-note-triplet turn, F–Bb, ending open on G). Bars 5–8 answer it, climaxing on a held D5 over G in bar 6 and closing on an open E–A. Long notes swell through CC1/CC11. Velocity 78–115 |
| Trumpets | 57 Trumpet | 2 | A4–A5 | D–A–D eighth-triplet calls, about 50% note length, placed only in the horn gaps (bars 2, 4, 6 and 8), plus marcato open-5th stabs on the downbeats of bars 1 and 5. Velocity 94–127 |
| Trombones & Tuba | 58 Trombone / 59 Tuba | 3 / 4 | G1–D3 | Marcato stab on every downbeat (65% length, velocity 116–127), then a sustained pedal (root plus the 5th below = open 4th). Tuba doubles the root an octave lower. Triplet pickups into bars 5 (A–B–C → D) and 8 (D–C–B → A) |
| Timpani | 48 Timpani | 5 | D2 / A2 only | D–A quarter-note pulse with eighth- and quarter-triplet bursts. 32nd-note rolls over beats 3–4 of bars 4 and 8, velocity 60 → 120, landing on the next downbeat. Accented downbeats at 120–127 |

**Loop safety**, checked by `verify()` every time the file is generated:
- every note-off is at or before tick 15,360, and every track's end-of-track is exactly 15,360
- the first notes start at tick 0, so there is no lead-in silence
- CC7, CC1 and CC11 are written at tick 0 on every channel, so each pass starts from the same controller state
- no overlapping notes on the same pitch and channel

Regenerate it with: `pip install mido && python3 midi/generate_cue.py midi/Bardbarian_IronOath_Dm_110bpm.mid`. CI regenerates the file and fails if it differs from the committed one.

---

## The synth: Bardbarian Orchestra

Everything is synthesized, with no samples. The plugin binaries are a few MB.

| Ch | Instrument | Engine |
|---|---|---|
| 1 | Horn Ensemble | 5-voice unison saw + pulse, low cutoff and formants at about 400/1000 Hz: **dark, round** |
| 2 | Trumpets | 3-voice unison, pulse-heavy, high cutoff, formants at 1250/2700 Hz: **bright, edgy** |
| 3 | Trombones | 4 voices, narrow pulse, resonant filter, more saturation: **buzzy** |
| 4 | Tuba | 3 voices, mostly saw, low cutoff, formants at 230/620 Hz: **deep, soft-edged** |
| 5 | Timpani | Modal membrane: 7 complex resonators at ratios 1.0, 1.5, 1.99, 2.44, 2.98, 3.53 plus a short 0.62 "bowl" thump, excited by a half-sine mallet pulse and a felt-noise transient |

Brass details:
- Polyblep oscillators with slow per-voice ensemble drift and delayed vibrato
- Two 12 dB SVF low-passes whose cutoff opens with loudness, the way real brass brightens
- Two formant band-passes for the bell tone
- Band-passed breath noise and tanh saturation
- **CC1** sets brightness (filter cutoff and formant shift). **CC11** (and CC7) sets loudness
- **Velocity above 110 triggers a marcato "blat"**: a lip scoop of up to 90 cents from below, a band-passed noise burst, and a short spike in cutoff and drive

Timpani details:
- Hard hits start up to half a semitone sharp and glide down, like a stretched membrane
- Repeated hits excite the same resonators instead of restarting them, so 32nd-note rolls blend into a continuous roar

Global:
- **Concert hall reverb:** early reflections, input diffusion and an 8-line modulated feedback delay network. Size sets room scale, RT60 (0.9–5.5 s), damping and pre-delay
- **Orchestral seating:** horns left-centre (their reverb send is wetter, since the bells face the back wall), trumpets right, trombones and tuba centre-right, timpani centre-rear (7 ms later, darker, wetter)
- **Master limiter:** 1.5 ms lookahead, -1 dBFS ceiling

**UI:**
- One panel per instrument with Level, Pan, Brightness, Attack and Release (on timpani: Level, Pan, Mallet, Softness, Ring)
- Global Reverb Size, Reverb Wet/Dry and Master
- Preset menu: **Conan-Style Full Orchestra**, **Dry Studio**, **Cavern Hall** (also exposed as host programs)
- The standalone app adds **Load MIDI and Play**, Play, Stop and a **Loop** toggle. Looping is sample-accurate: pass *n* starts at exactly *n* × the file length

### Using it
- **Standalone:** open the app, click **Load MIDI and Play**, pick `Bardbarian_IronOath_Dm_110bpm.mid`, and leave **Loop** on.
- **In a DAW:** import the MIDI file and route all four tracks to one Bardbarian instance. It responds to channels 1–5 as above, ignores channels 6–16, and ignores program changes because the channels are fixed.

---

## Building from source

You need CMake 3.22 or newer and a C++17 compiler. JUCE 8.0.4 is fetched automatically. To build offline, add `-DFETCHCONTENT_SOURCE_DIR_JUCE=/path/to/JUCE`.

**Linux** (Ubuntu 22.04 or newer):
```bash
sudo apt-get install -y build-essential cmake ninja-build libasound2-dev libx11-dev libxrandr-dev \
  libxinerama-dev libxcursor-dev libxext-dev libxcomposite-dev libfreetype-dev libfontconfig1-dev \
  libgl1-mesa-dev libcurl4-openssl-dev
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build build
# build/Bardbarian_artefacts/Release/{VST3,Standalone}, build/bardrender_artefacts/Release/bardrender
```

**macOS** (Xcode 15 or newer; builds a Universal arm64 + x86_64 binary by default):
```bash
cmake -S . -B build -G Xcode
cmake --build build --config Release
# VST3, AU (.component) and Standalone (.app) under build/Bardbarian_artefacts/Release
```

**Windows** (Visual Studio 2022, x64):
```bat
cmake -S . -B build -G "Visual Studio 17 2022" -A x64
cmake --build build --config Release
```

**Render the demos** (needs `ffmpeg` with libmp3lame):
```bash
tools/render_demos.sh build/bardrender_artefacts/Release/bardrender midi/Bardbarian_IronOath_Dm_110bpm.mid demos
# or render one file:
bardrender --midi cue.mid --out mix.wav [--loops N | --loop-ready] [--tail SEC] \
           [--solo horns|trumpets|lowbrass|timpani] [--preset "Cavern Hall"]
```
The engine is deterministic: the same MIDI and preset always render the same audio.

---

## Releases, signing and notarization

Every push runs `.github/workflows/build-release.yml`. It:
1. builds on Ubuntu, Windows and macOS (Universal)
2. validates the VST3 with pluginval at strictness 8
3. renders the six demos on Linux
4. packages the `.tar.gz`, the Inno Setup `.exe` and the `.pkg`
5. publishes everything to the `v1.0.0` GitHub release

Signing happens only when these repository secrets exist. Without them the installers are still built, but named `…-unsigned`:

| Secret | Used for |
|---|---|
| `WINDOWS_CERT_PFX_BASE64`, `WINDOWS_CERT_PASSWORD` | Authenticode signing (signtool, SHA-256, timestamped) of the plugin, the apps and the installer |
| `MACOS_CERT_APP_P12_BASE64`, `MACOS_CERT_INSTALLER_P12_BASE64`, `MACOS_CERT_PASSWORD` | Developer ID Application and Installer certificates (.p12, base64) |
| `MACOS_DEV_ID_APP`, `MACOS_DEV_ID_INSTALLER` | Identity names, e.g. `Developer ID Application: Your Name (TEAMID)` |
| `APPLE_ID`, `APPLE_TEAM_ID`, `APPLE_APP_PASSWORD` | `notarytool submit --wait` followed by `stapler staple` |

---

## Licence

The source code is licensed under the **GNU AGPL v3** (see `LICENSE`), which is what JUCE's free licence requires. To ship closed-source builds you need a commercial JUCE licence. All music and sound in this repository were made for this project, with no samples or third-party recordings.
