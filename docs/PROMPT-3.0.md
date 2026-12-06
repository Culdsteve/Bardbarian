# Bardbarian 3.0: the build prompt (archived)

This is the prompt **Bardbarian 3.0** (the *Arpventcha Bardbarian edition*) was built from. You can hand it to a developer or a coding agent as the spec. The code in this repository implements all of it.

### ⬇️ Download

- **Windows installer (VST3 + standalone):** [Bardbarian-3.0.0-Windows-x64-Setup-unsigned.exe](https://github.com/Culdsteve/Bardbarian/releases/download/v3.0.0/Bardbarian-3.0.0-Windows-x64-Setup-unsigned.exe)
- **Windows portable zip (no installer):** [Bardbarian-3.0.0-Windows-x64-Portable.zip](https://github.com/Culdsteve/Bardbarian/releases/download/v3.0.0/Bardbarian-3.0.0-Windows-x64-Portable.zip)
- **All downloads (Linux too):** [Release v3.0.0](https://github.com/Culdsteve/Bardbarian/releases/tag/v3.0.0)

The installer is not code-signed. If Windows SmartScreen warns about it, choose *More info → Run anyway*.

**Audio examples:** the 3.0 demo MP3s and MIDI files are attached to the [v3.0.0 release](https://github.com/Culdsteve/Bardbarian/releases/tag/v3.0.0).


---

## The prompt

> **Bardbarian update.** Bardbarian is getting a major overhaul. Take the current code, GUI and features from **Arpventcha** and use them to replace Bardbarian's GUI and features. From Bardbarian, keep only the **music generation, the synths and instruments, the music styles, the song names and the presets**. It basically becomes *Arpventcha, Bardbarian edition*: it generates **arps and motifs in the style Bardbarian makes now**, with lots of **thunderous brass and horn sections, timpani and strings** for epic and battle music. This is a strong contrast to the peaceful ambient material Arpventcha generates. The colour scheme can stay the same, but add other colour schemes as well.
>
> ### 1. Product
> - A **Windows x64 VST3 instrument** plus a standalone app with the same UI. Use JUCE 8 + CMake, the MSVC static runtime and an Inno Setup installer, and also ship a portable zip. Linux builds come from the same code.
> - Keep the plugin identity (manufacturer `Bdba`, plugin `Bdb2`, bundle id `com.bardbarian.synth`), so DAWs see it as the same instrument, now at **version 3.0.0**.
> - The plugin outputs MIDI as well as audio: right hand on channel 1, left hand on channel 2.
>
> ### 2. Everything from Arpventcha
> - **Generator:** Arp / Motif modes with styles; Density, Range, Rest, Speed, Length (1–16 bars) and Loop End knobs; the big **dice** (rolls the context and the clip) and **Variation**. Every setting can be locked 🔒 before rolling. Results are seeded and deterministic.
> - **Context row:** key, scale, time signature, BPM and chord progression, each lockable.
> - **Piano-roll sequencer:** select, draw, paint and erase tools; quantize, humanize, lengths, slide and scatter; move in scale ↑↓, octave transpose, duplicate and clear; snap grid; click to seek. The chord lane shows the progression. **Velocity and Gate lanes** have paint, lock and dice controls. Every note carries a letter label.
> - **Performance:** Play Arp As Chord (Octave, Power, Sus…), strum types with Strum and Vary knobs, Octave, Loop / Single, Restart On Release and Follow Host. Hold one key to play the clip in that key, or several keys to play it on each.
> - **Recording:** Rec, Loop Rec, Overdub and Rec Quantize. What you hear becomes the clip, strum included.
> - **Left hand:** a matching lower part generated from the right hand (same key, chords, metre and length), with its own figure, Density, Range, Rest, Octave, Play As Chord and preset or VST3 instrument. A RIGHT / LEFT switch chooses which hand the sequencer edits.
> - **Tabs:** Synth, FX (EQ presets per instrument category, unison, chorus, delay, tape echo, reverb), **Mixer** (cleanup, compressor, warmth and a limiter that never clips), Left Hand, **Patterns** (chain clips into longer themes), **Instrument (VST3)** (host any VST3 per hand, with templates that store both hands) and **Batch** (1–100 files, MIDI / MP3 / WAV, dice each file, runs in the background).
> - **Export** what you hear: MIDI (two tracks, one per hand), MP3 (bundled encoder), WAV, and drag-to-DAW. Export key and octave are adjustable. File names follow `"Key Scale BPM - Name"`. MIDI import works from the button or by drag and drop.
> - Undo / redo, presets, a scalable UI (base size 1600×1000), maximize, and panic.
>
> ### 3. The Bardbarian sound replaces the ambient synth
> - Each hand plays an **orchestral section** made from Bardbarian's sample-free hybrid orchestral engine (virtual analog, formant/vocal and modal/physical synthesis). Its **11 instruments** are Horn ensemble, Trumpets, Trombones, Tuba, Timpani, Low strings, High strings, SATB choir, Oboe, Percussion (gran cassa, toms, tenor drum, snares, anvils) and Flute.
> - A section is **up to 3 layered instruments**, each with its own octave and level (e.g. horns + trombones an octave down + tuba). It is voiced by one of Bardbarian's **hall presets**, with centred **character knobs** (Brightness, Attack, Release, Ensemble, Drive, Vibrato, Tone, **Marcato**) that bend the preset's voicing. Marcato pushes accents into the brassy "blat". The section also has Pan, Seating Width, Hall Size, Hall Mix and Section Level controls.
> - When the percussion layer receives melodic notes, it maps register to drums: low notes go to the gran cassa and toms, the middle range to tenor drum and snares, and the top to anvils.
> - **Presets** (more than 30) are grouped by category: **Brass, Strings, Percussion, Choir, Woodwinds, Tutti**. Examples: Thunder Horns, Steel Trumpets, Marcato War Brass, Heroic Fanfare, Doom Tuba, Low Strings Ostinato, Battle Strings, Grinding Wheel, War Timpani, Battle Drums, Anvil Forge, Barbarian Choir, Chant of Doom, Funeral Choir, Solo Oboe, Flute of the Steppe, Thunderous Tutti, Steel & Thunder, Epic Unison, Riders of Wrath. An **intelligent Random Preset** stays within a category.
> - The mixer defaults to **"Battle Master"**: glued and punchy, keeps the brass bite and catches peaks. **"Thunder Hall"** is bigger and wetter. The FX defaults are drier because the orchestra has its own hall.
>
> ### 4. Generation in the Bardbarian styles ("sagas")
> - A **Saga** box (lockable) holds the seven Bardbarian music styles. Each one sets the key, mode, metre, tempo, progression, both hands' figures and both hands' presets:
>
>   | Saga | Key / mode | Metre | BPM | Right hand | Left hand |
>   |---|---|---|---|---|---|
>   | Forge March | G minor | **12/8 + 10/8** (3+3+2+2+2 / 3+3+2+2) | 128 | Horn Call · Thunder Horns | Gear Ostinato · Thunder Low Strings |
>   | Wheel of Toil | A minor | 4/4 | 96 | Hammer & Anvil · Grinding Wheel | Power Octaves · Timpani & Gran Cassa |
>   | Riders of Wrath | D Phrygian | **4/4 + 3/4** | 100 | Barked Chant · Chant of Doom | Tritone Stabs · Doom Tuba |
>   | Steel Fanfare | G minor, major-chord progression III VII VI VII | 4/4 | 112 | Fanfare Call · Heroic Fanfare | Timpani Roll · War Timpani |
>   | Tender Oath | D Dorian | 4/4 | 62 | Love Theme · Solo Oboe | Open Fifths · Full Strings |
>   | Funeral Pyre | C minor | 4/4 | 54 | Leitmotif A · Funeral Choir | Power Octaves · Pyre Chorale |
>   | Hyborian Battle | E minor | **7/8 + 9/8** (2+2+3 / 2+2+2+3) | 150 | Battle Ostinato · Battle Strings | Hammer & Anvil · Battle Drums |
>
> - **Arp styles:** Gear Ostinato, Hammer & Anvil, Galloping Triplets, Open Fifths, Power Octaves, Rising Siege, Falling Doom, Warpath, Tritone Stabs, Timpani Roll, Battle Ostinato, and **Score Ostinato** (the string part of a full Bardbarian composition).
> - **Motif styles:** **Leitmotif A / B (Score)** (taken from Bardbarian's composer), Horn Call, Fanfare Call, Barked Chant, **Dies Irae** (the public-domain chant), Love Theme and Battle Cry. No film melodies are quoted: every theme is generated.
> - Figures accent the start of each additive group, and a wide range doubles the accents an octave below. **Alternating metres** count as one bar pair on the grid. The ruler shows both metres, and MIDI export writes alternating time signatures, which import detects again.
> - Battle-ready **progressions** (i i VII VI, i VI VII i, i iv VI v, i II i II …) and metres (10/8, 12/8+10/8, 7/8+9/8, 4/4+3/4 …) are added to Arpventcha's lists.
> - **Song names** use Bardbarian's vocabulary for each saga, e.g. *Forge March of the Iron Steppe*, *The Venom Doom*, *Skirmish of the Thundering Red Plains*.
>
> ### 5. Colour schemes
> Keep Bardbarian's bronze-and-blood look as the default theme, **Bronze Age**, and add **Blood Moon, Iron Steppe, Serpent Temple and Ashen Pyre**. Arpventcha's eight themes remain available.
>
> ### 6. Deliverables
> A self-test (generator, sagas, metres, player, orchestra, every preset, mixer limiter, MP3 encoder) that runs in CI on Linux and Windows. A pluginval pass at strictness 8. Demo MP3s with matching two-track MIDI files. A GitHub release with the Windows installer, a portable zip and a Linux tarball.


The 3.1 update prompt is in [PROMPT.md](../PROMPT.md).
