# Bardbarian 3.2

**Epic barbarian arp & motif generator.** Bardbarian 3 is a Windows VST3 instrument and standalone app, and the *Arpventcha Bardbarian edition*. It has Arpventcha's whole workflow: generator with song sections, piano roll, chord-play, recording, a playable Patterns chain, VST3 hosting, Mixer and Batch export. All of it now drives Bardbarian's sample-free orchestra: **thunderous brass and horn sections, timpani, strings and choir** for epic and battle music.

### ⬇️ [Download for Windows (installer)](https://github.com/Culdsteve/Bardbarian/releases/download/v3.2.0/Bardbarian-3.2.0-Windows-x64-Setup-unsigned.exe) · [portable zip](https://github.com/Culdsteve/Bardbarian/releases/download/v3.2.0/Bardbarian-3.2.0-Windows-x64-Portable.zip) · [all downloads](https://github.com/Culdsteve/Bardbarian/releases/tag/v3.2.0)

The installer puts `Bardbarian.vst3` in `C:\Program Files\Common Files\VST3\` and adds the standalone app to the Start menu. It is not code-signed, so if SmartScreen warns, choose *More info → Run anyway*. The 3.2 update prompt is in [PROMPT.md](PROMPT.md) (3.1: [docs/PROMPT-3.1.md](docs/PROMPT-3.1.md), 3.0: [docs/PROMPT-3.0.md](docs/PROMPT-3.0.md)), and quick-start notes are in [packaging/README-Windows.txt](packaging/README-Windows.txt).

![Bardbarian 3.2, Bronze Age theme](docs/img/tab0.png)

## What's new in 3.2

- **Bass.** A **Bass** button in the toolbar, between **FX** and **Quantize**, adds a bass line that matches the sequence: the chord root (from the progression lane) on every bar's downbeat, plus root / fifth / octave on the beats where the figure plays, kept under it. Bass notes are drawn in **their own colour**. While Bass is on, every new clip gets a fresh matching bass; switching it off removes it (both undoable). The bass plays through the orchestra / hosted VST3, FX and Mixer, but is never chorded, strummed or recorded.
- **Separate bass MIDI file.** When the clip has a bass, MIDI export (button, drag-to-DAW, chain and Batch) writes **two files**: the figure, and the bass with **Bass** after the name, e.g. `G Natural Minor 128bpm Intro - Forge of the Hammered Iron Steppe Bass.mid`. MP3 / WAV include the bass.
- **Song type in file names.** The section (Intro, Verse, Pre-Chorus, Chorus, Bridge, Breakdown, Build-Up, Climax, Ending) goes after the BPM and right before the name: `G Natural Minor 128bpm Ending - Name.mid`. A chained pattern has no single section, so it has none in its name.
- **Generator templates.** A **Templates** button in the top bar saves the current app settings **including every lock** (all knobs, performance, orchestra, FX and Mixer parameters, saga, mode / style / section, key, scale, metre, BPM, progression, note length, Bass on/off, export key / octave) to `Documents/Bardbarian/Generator Templates/*.bardgen`, and loads them back. No notes are stored; loading regenerates the clip with the template's settings (undoable).
- **Note length.** A **Length** dropdown with a lock next to the chord progression: Free, 1/1, 1/2, 1/4., 1/4, 1/4 T, 1/8., 1/8, 1/8 T, 1/16, 1/16 T, 1/32, Legato. It sets every note in the sequencer (and the bass) to that length and keeps applying to new clips. The dice rolls it unless it is locked.
- The rendered MP3 demos were removed from the repository to save space. The demo MIDI files stay.

## What's new in 3.1

- **Song sections.** A lockable **Section** box above the Arpeggio / Motif box: Intro, Verse, Pre-Chorus, Chorus, Bridge, Breakdown, Build-Up, Climax and Ending. The generated MIDI matches the section. An Intro thins out over a tonic pedal, a Chorus doubles its accents an octave down, a Bridge moves to the other side of the key, a Build-Up hammers into the next bar, and an Ending closes on a fortissimo tonic chord.
- **Pattern chain.** Use **+ Add Sequencer To Chain** to add the clip in the sequencer straight to the chain. **Play / Stop** plays the chain, highlighting the current row, and the chain has its own **DRAG MIDI / MIDI / MP3 / WAV** export.
- **One part.** The left hand / right hand split is gone. There is one sequencer and one instrument, as in the original Arpventcha style. Old sessions still load.
- **Cleaner toolbar.** Select (a pointer arrow), Select All (a dotted square) and None (a cancel symbol) sit together. The keyboard and clock icons are gone.

![Patterns tab: chain play / stop, add from sequencer, export](docs/img/tab3.png)

## What's new in 3.0

- **Arpventcha's GUI and features** replace Bardbarian 2's loop-composer UI.
- **Sagas.** The seven Bardbarian styles drive the generator: Forge March (12/8+10/8), Wheel of Toil, Riders of Wrath (Phrygian, 4/4+3/4), Steel Fanfare, Tender Oath, Funeral Pyre and Hyborian Battle (7/8+9/8). Each saga sets key, mode, metre, tempo, progression, figure and preset. It is lockable, and the dice stays inside it.
- **Battle figures.** Arp styles: Gear Ostinato, Hammer & Anvil, Galloping Triplets, Power Octaves, Rising Siege, Falling Doom, Warpath, Tritone Stabs, Timpani Roll, Battle Ostinato and Score Ostinato. Motif styles: Leitmotif A/B (from Bardbarian's composer), Horn Call, Fanfare Call, Barked Chant, Dies Irae, Love Theme and Battle Cry. Accents land on the additive groups.
- **Mixed metres** (12/8+10/8, 7/8+9/8, 4/4+3/4 …). The ruler shows both metres, and MIDI is written with alternating time signatures.
- **Orchestral sections.** The instrument layers up to 3 of the 11 Bardbarian instruments, each with its own octave and level. A section is voiced by a hall preset and bent by Character knobs, including **Marcato** for the brass blat. There are 32 presets in Brass / Strings / Percussion / Choir / Woodwinds / Tutti, plus an intelligent random preset.
- **Bardbarian song names** for each saga, e.g. *Forge March of the Iron Steppe*.
- **Mixer presets** Battle Master (the default) and Thunder Hall. EQ presets match the orchestra's instrument types.
- **New themes:** Bronze Age (the default bronze & blood look), Blood Moon, Iron Steppe, Serpent Temple and Ashen Pyre, plus Arpventcha's eight.

## MIDI examples

Each example is one song section, generated by the plugin. (The rendered MP3s were removed from the repository to save space; open the MIDI in the plugin to hear them.) Demos 1–3 share a seed: the same horn call as an Intro, a Verse and a Chorus. Demo 13 chains them in the Patterns tab.

| # | Generated name | Demo | Section | Instrument | Figure | Key & metre | BPM | Shows |
|---|---|---|---|---|---|---|---|---|
| 1 | **Forge of the Hammered Iron Steppe** | Forge March: Intro · [MIDI](docs/audio/01-G-Natural-Minor-128bpm-Forge-of-the-Hammered-Iron-Steppe.mid) | Intro | Thunder Horns | Motif / Horn Call | G Natural Minor, 12/8+10/8 | 128 | Intro: sparse and soft over a low tonic pedal, growing |
| 2 | **Forge of the Hammered Iron Steppe** | Forge March: Verse · [MIDI](docs/audio/02-G-Natural-Minor-128bpm-Forge-of-the-Hammered-Iron-Steppe.mid) | Verse | Thunder Horns | Motif / Horn Call | G Natural Minor, 12/8+10/8 | 128 | Verse: the horn call as written (same seed as the Intro) |
| 3 | **Forge of the Hammered Iron Steppe** | Forge March: Chorus · [MIDI](docs/audio/03-G-Natural-Minor-128bpm-Forge-of-the-Hammered-Iron-Steppe.mid) | Chorus | Thunder Horns | Motif / Horn Call | G Natural Minor, 12/8+10/8 | 128 | Chorus: denser, louder, accents doubled an octave down |
| 4 | **Quarry Millstone** | Wheel of Toil: Pre-Chorus · [MIDI](docs/audio/04-A-Natural-Minor-96bpm-Quarry-Millstone.mid) | Pre-Chorus | Grinding Wheel | Arp / Hammer & Anvil | A Natural Minor, 4/4 | 96 | Pre-Chorus: crescendo and a rising pickup |
| 5 | **The Venom Doom** | Riders of Wrath: Bridge · [MIDI](docs/audio/05-D-Phrygian-100bpm-The-Venom-Doom.mid) | Bridge | Chant of Doom | Motif / Barked Chant | D Phrygian, 4/4+3/4 | 100 | Bridge: the chant over the relative-major side (i -> VI) |
| 6 | **Steel Fanfare of the Bronze Gate** | Steel Fanfare: Climax · [MIDI](docs/audio/06-G-Natural-Minor-112bpm-Steel-Fanfare-of-the-Bronze-Gate.mid) | Climax | Heroic Fanfare | Motif / Fanfare Call | G Natural Minor, 4/4 | 112 | Climax: everything marcato, top line doubled up |
| 7 | **Lonely Promise** | Tender Oath: Breakdown · [MIDI](docs/audio/07-D-Dorian-62bpm-Lonely-Promise.mid) | Breakdown | Solo Oboe | Motif / Love Theme | D Dorian, 4/4 | 62 | Breakdown: stripped back, low and sustained |
| 8 | **Funeral Pyre: Funeral Barrow** | Funeral Pyre: Ending · [MIDI](docs/audio/08-C-Natural-Minor-54bpm-Funeral-Pyre-Funeral-Barrow.mid) | Ending | Funeral Choir | Motif / Leitmotif A (Score) | C Natural Minor, 4/4 | 54 | Ending: broadens into a final fortissimo tonic chord |
| 9 | **The Red Battle** | Hyborian Battle: Build-Up · [MIDI](docs/audio/09-E-Natural-Minor-150bpm-The-Red-Battle.mid) | Build-Up | Battle Strings | Arp / Battle Ostinato | E Natural Minor, 7/8+9/8 | 150 | Build-Up: from almost nothing to a hammering roll |
| 10 | **Skirmish of the Thundering Red Plains** | Hyborian Battle: Chorus · [MIDI](docs/audio/10-E-Natural-Minor-150bpm-Skirmish-of-the-Thundering-Red-Plains.mid) | Chorus | Marcato War Brass | Arp / Galloping Triplets | E Natural Minor, 7/8+9/8 | 150 | Chorus + Galloping Triplets on Marcato War Brass |
| 11 | **Forge March: Tempered March** | Chord mode: power-chord stabs · [MIDI](docs/audio/11-G-Natural-Minor-128bpm-Forge-March-Tempered-March.mid) | Chorus | Thunderous Tutti | Arp / Power Octaves (chord: Power (5th)) | G Natural Minor, 12/8+10/8 | 128 | Play As Chord (Power 5th) + tight Down strum |
| 12 | **Bone Altar Doom** | Dies Irae: Verse · [MIDI](docs/audio/12-D-Phrygian-100bpm-Bone-Altar-Doom.mid) | Verse | Choir & Trombones | Motif / Dies Irae | D Phrygian, 4/4+3/4 | 100 | Motif / Dies Irae (the public-domain chant) |
| 13 | **Forge March Pattern Chain** | Pattern chain: Intro, Verse, Chorus x2 · [MIDI](docs/audio/13-G-Natural-Minor-128bpm-Forge-March-Pattern-Chain.mid) | Intro → Verse → Chorus ×2 | Thunder Horns | Motif / Horn Call | G Natural Minor, 12/8+10/8 | 128 | Demos 1–3 chained in the Patterns tab and exported as one file |

## Building

```bat
:: Windows (Visual Studio 2022)
cmake -S . -B build -G "Visual Studio 17 2022" -A x64 -DBARD_BUILD_RENDER_TOOL=ON
cmake --build build --config Release
build\BardbarianRender_artefacts\Release\BardbarianRender.exe --selftest
:: build\Bardbarian_artefacts\Release\VST3\Bardbarian.vst3 and ...\Standalone\Bardbarian.exe
```

On Linux, build with `-G Ninja` and the JUCE Linux dependencies (see the CI workflow). `BardbarianRender docs/audio` re-renders the demos.

## Source layout

```
Source/PluginProcessor.*        track, chain player, sagas, sections, state, MIDI out
Source/PluginEditor.*           main window (generator, performance, toolbar, context row, tabs)
Source/GUI/                     piano roll, Synth / FX / Mixer / Patterns / VST3 / Batch tabs, themes
Source/Engine/Generator.*       sagas, song sections, arp & motif styles, rests, loop end
Source/Engine/Composer.*        Bardbarian composer (leitmotifs and score parts for the generator)
Source/Engine/OrchestraEngine.* hybrid orchestral synth (11 instruments, hall, limiter)
Source/Engine/HybridSynth.*     the orchestral section (3 layers + character knobs)
Source/Engine/SynthPresets.*    the 32 orchestra presets and random preset generator
Source/Engine/NameGenerator.*   Bardbarian song names
Source/Engine/FxChain.*, Mixer.* FX and mastering chain
Tools/RenderDemos.cpp           self-test and demo renderer
ThirdParty/shine                MP3 encoder (LGPL)
```

## License

See [LICENSE](LICENSE). The shine MP3 encoder is LGPL v2 ([ThirdParty/shine/COPYING](ThirdParty/shine/COPYING)).
