# Bardbarian: the build prompt

This is the prompt Bardbarian 2.0 was built from. You can hand it to a developer or a coding agent as the spec. The code in this repository implements all of it.

**Download:** [Bardbarian for Windows (VST3 + standalone), latest release](https://github.com/Culdsteve/Bardbarian/releases/latest). Linux and macOS builds are on the same page.

**Audio examples:** [listen below](#audio-examples). Every example was composed by the generator and played by the built-in synth, with no samples and no editing.

---

## The prompt

> **Build "Bardbarian": a Windows VST3 instrument that composes and plays loops in the style of the 1982 *Conan the Barbarian* score by Basil Poledouris.**
>
> ### 1. Product
> - A **VST3 instrument plugin for Windows x64** (Visual Studio 2022, static runtime, Inno Setup installer). Also build a standalone app with the same UI, and a command-line renderer for batch work and CI. Linux and macOS builds are welcome but not required.
> - Use **JUCE 8 + CMake**. Keep all DSP and composition code in plain C++17 with no JUCE dependency, so the plugin, the standalone app and the CLI share one engine and sound identical.
> - **One button generates a MIDI sequence** ("FORGE A LOOP"). A second button picks a new random seed and generates. Settings do nothing until a button is clicked, and the same settings plus seed must always produce the same loop.
> - Generated **loops are 30 seconds to 2 minutes** long. They are made of whole phrases, and the last phrase leads back into the first so the loop repeats seamlessly.
> - **Exports:**
>   - **MIDI:** Type 1, 480 PPQ, one track per instrument on its own channel. Include the tempo map, every metre change, the key signature, track names, GM program changes, and the choir's Latin syllables as lyric events. Every track ends exactly at the loop length.
>   - **WAV:** 48 kHz, 24-bit.
>   - **MP3:** 320 kbps, with an encoder bundled in the plugin (no external LAME). Write an Info/LAME header so playback is gapless.
>   - Audio exports are **loop-ready**: the reverb and drum tails of the previous pass are already wrapped into the start of the file.
> - **MIDI drag and drop:** drag a chip from the plugin onto a DAW track to drop the whole multitrack loop as a .mid file. Drag an instrument's lane label to drop only that part.
> - **Playback:**
>   - **Preview** plays the loop through the built-in synth.
>   - **Follow DAW transport** plays it in sync with the host's play position and tempo.
>   - Incoming MIDI from the DAW also plays the synth, either multitimbral (channel *n* = instrument *n*) or with every channel routed to one chosen instrument.
>
> ### 2. The built-in hybrid synth (no samples)
> Use three synthesis families in one engine:
> - **Virtual analog:** unison polyBLEP saw/pulse oscillators with slow ensemble drift, two resonant SVF low-passes that open with loudness, saturation, and breath/bow noise.
> - **Formant / vocal:** fixed formant pairs give the brass bells and the string bodies. A 3-formant vowel bank (A E I O U, set by CC20) gives the choir. Add a band-passed consonant burst for barked syllables.
> - **Modal / physical:** complex-resonator banks for the timpani, gran cassa, snare, toms, tenor drum, suspended cymbal, tam-tam (dense inharmonic plate that blooms after the hit) and anvils (free-bar partials 1, 2.76, 5.40 and 8.93).
>
> Instruments, one per MIDI channel: 1 Horn ensemble · 2 Trumpets · 3 Trombones · 4 Tuba · 5 Timpani · 6 Low strings · 7 High strings · 8 SATB choir · 9 Oboe / English horn · 10 Percussion (GM-style key map) · 11 Flute.
>
> Synth controls per instrument: Level, Pan, Brightness (Mallet), Attack (Softness), Release (Ring), Ensemble, Drive, Vibrato, Tone (Tune). Global controls: hall reverb size and wet/dry mix (8-line FDN with early reflections), master level, and a look-ahead limiter at -1 dBFS.
>
> Behaviour:
> - Velocity above 110 triggers a **marcato/pesante "blat"** on brass: a lip scoop from below, a noise burst, and a brief jump in brightness and drive.
> - CC1 controls brightness and CC11/CC7 control loudness.
> - Instruments sit in orchestral seats with a matching reverb send. Horns sit left with their bells to the back wall. Percussion and choir sit at the rear, later, darker and wetter.
> - Ship 5 presets: Bronze Age Hall, Forged Steel (gritty), Dry Studio, Cavern of Doom, Tender Chamber.
>
> ### 3. The composer: musical rules from the style notes
> **Style.** Post-Romantic neo-classicism, not 1980s pop. Use Stravinsky-like primal, percussive ostinati and Orff-like massive ritual choir writing. Villain material uses Latin text and quotes the medieval **Dies Irae**, which is public domain. All other themes must be **generated originals**: never quote the film's melodies.
>
> **Leitmotifs.** Each loop has two generated themes (A and B), and the arrangement re-orchestrates them from section to section, as an opera does: horns, then horns with high strings, then full brass with choir, and so on. Phrases are 4 bars, in question-and-answer form, with a motivic sequence in bar 3.
>
> **Form.** Pick a section plan from the length: Intro, A, A2, B, B2, Break, A3 (climax).
>
> **Harmony.** Modal minor: Aeolian and Dorian, Phrygian for the doom material, harmonic minor optional.
> - Brass and strings use open fifths and octaves, with no thirds in the power material.
> - Heroic sections lift to the relative major (for example G minor to B-flat major).
> - Sorcery and doom material uses tritones, the bII chord and chromatic motion.
>
> **Rhythm and metre.** Avoid square 4/4 marches. Ostinati in the low strings, tuba and timpani interlock like gears.
>
> **Seven styles:**
> | Style | Metre and tempo | Character |
> |---|---|---|
> | Forge March | 12/8 (3+3+2+2+2) alternating with 10/8 (3+3+2+2), quarter = 128 (dotted-quarter pulse about 85) | Horn theme, gear ostinato, gran cassa, tenor drums, anvils |
> | Wheel of Toil | 4/4, accelerando from 0.82× to 1.16× tempo across the loop | Grinding ostinato that layers up to full choir |
> | Riders of Wrath | 4/4, 3/4, 4/4, 5/4 | Barked Latin chant, the Dies Irae, tritone stabs, snare and toms |
> | Steel Fanfare | 4/4 with a 6/4 extension | Heroic brass in the relative major, trumpet triplet calls, timpani rolls |
> | Tender Oath | 4/4 adagio about 62 with rubato and cadential ritardando | Solo oboe, warm strings, flute counter-line |
> | Funeral Pyre | 4/4 about 54, rubato | Legato choir, low-brass chorale, tam-tam swells |
> | Hyborian Battle | 7/8 (2+2+3) ×3 then 9/8 | Sixteenth-note string ostinati, brass stabs, tom fills |
>
> **Performance rules:**
> - Marcato brass accents use velocity 112–127.
> - Choir pads use legato "Ah"/"O"; chant uses short, loud syllables.
> - The solo oboe gets warm vibrato and legato phrasing.
> - Expression is written as CC11 per phrase and CC1 swells per bar. CC7, CC11 and CC1 are reset at tick 0 so every pass starts the same.
>
> **Composer controls:** Style, Key (style default or any minor tonic), Mode, Tempo (style default or 40–200 BPM), Loop length (30 s – 2:00), Intensity, Seed, and toggles for Choir, Percussion and Accelerando.
>
> ### 4. UI
> - Dark bronze theme at 1200×790.
> - Left: the Composer panel.
> - Centre: a piano-roll overview with one lane per instrument, bar numbers, metre labels and a playhead. Under it: the transport, the export buttons and the drag chip.
> - Bottom: the Hybrid Synth panel, with instrument tabs, nine knobs for the selected instrument, a one-line description of its synthesis model, the global knobs and MIDI input routing.
>
> ### 5. Deliverables and acceptance
> - A GitHub Actions workflow that builds on Windows, Linux and macOS and validates the VST3 with pluginval (strictness 8).
> - The workflow also renders one example per style (MIDI + MP3 + WAV), packages the installers, and publishes a GitHub Release with download links.
> - Acceptance checks:
>   - Every style renders 30–120 s loops with no clipping above -1 dBFS.
>   - Exported MIDI re-imports with the same metres and tempo map.
>   - Drag and drop works in Windows DAWs.
>   - The same seed gives the same loop.

---

## Audio examples

All seven were generated by `tools/render_demos.sh` (the composer plus the hybrid synth, loop-ready, 48 kHz, 192 kbps MP3). Their MIDI files are in [`examples/`](examples). The release page also has 320 kbps MP3 and 24-bit WAV versions.

| # | Listen | Style | Key / metre / tempo | Length | MIDI |
|---|---|---|---|---|---|
| 1 | [▶ Forge March](docs/audio/01_Forge_March_Gm.mp3) | Mixed-metre war march | G Aeolian · 12/8 + 10/8 · 128 BPM | 1:01.9 | [mid](examples/01_Forge_March_Gm.mid) |
| 2 | [▶ Riders of Wrath](docs/audio/02_Riders_of_Wrath_Dm.mp3) | Latin chant, Dies Irae | D Phrygian · 4/4 + 3/4 + 5/4 · 100 BPM | 0:48.0 | [mid](examples/02_Riders_of_Wrath_Dm.mid) |
| 3 | [▶ Wheel of Toil](docs/audio/03_Wheel_of_Toil_Am.mp3) | Accelerating ostinato | A Aeolian · 4/4 · 79 → 111 BPM | 1:01.3 | [mid](examples/03_Wheel_of_Toil_Am.mid) |
| 4 | [▶ Steel Fanfare](docs/audio/04_Steel_Fanfare_Gm.mp3) | Heroic relative major | G minor → B♭ · 4/4 + 6/4 · 112 BPM | 0:48.2 | [mid](examples/04_Steel_Fanfare_Gm.mid) |
| 5 | [▶ Tender Oath](docs/audio/05_Tender_Oath_Dm.mp3) | Rubato love theme | D Dorian · 4/4 · ~62 BPM | 0:47.4 | [mid](examples/05_Tender_Oath_Dm.mid) |
| 6 | [▶ Funeral Pyre](docs/audio/06_Funeral_Pyre_Cm.mp3) | Elegy | C Aeolian · 4/4 · ~54 BPM | 0:54.6 | [mid](examples/06_Funeral_Pyre_Cm.mid) |
| 7 | [▶ Hyborian Battle](docs/audio/07_Hyborian_Battle_Em.mp3) | Asymmetric action | E Aeolian · 7/8 + 9/8 · 150 BPM | 0:30.0 | [mid](examples/07_Hyborian_Battle_Em.mid) |

To regenerate any of them, use the plugin (Style, Key, Length and Seed from the table) or the CLI:
```
bardgen --style forge --key G --length 60 --seed 1982 --mid forge.mid --mp3 forge.mp3
```

## Download

| File (on the [releases page](https://github.com/Culdsteve/Bardbarian/releases/latest)) | What it is |
|---|---|
| `Bardbarian-2.0.0-Windows-x64-Setup*.exe` | **Windows installer:** VST3 into `C:\Program Files\Common Files\VST3`, the standalone app, `bardgen.exe` and the examples |
| `Bardbarian-2.0.0-Linux-x64.tar.gz` | Linux VST3, standalone app and `bardgen`, with `install.sh` |
| `Bardbarian-2.0.0-macOS-Universal*.pkg` | macOS VST3, AU and app (added when a macOS runner is available) |
| `0x_*.mid / .mp3 / .wav` | The example loops |

Installers ending in `-unsigned` were built without a code-signing certificate, so Windows SmartScreen will ask for confirmation: choose **More info → Run anyway**.
