# Bardbarian 3.3

**Epic barbarian arp & motif generator.** Bardbarian 3 is a Windows VST3 instrument and standalone app, and the *Arpventcha Bardbarian edition*. It has Arpventcha's whole workflow: generator with song sections, piano roll, chord-play, recording, a playable Patterns chain, VST3 hosting, Mixer and Batch export. All of it now drives Bardbarian's sample-free orchestra: **thunderous brass and horn sections, timpani, strings and choir** for epic and battle music. Since 3.3, **Strings, Woodwinds, Brass and Drums** sections follow the sequence, each performed in a play style you choose.

### ⬇️ [Download for Windows (installer)](https://github.com/Culdsteve/Bardbarian/releases/download/v3.3.0/Bardbarian-3.3.0-Windows-x64-Setup-unsigned.exe) · [portable zip](https://github.com/Culdsteve/Bardbarian/releases/download/v3.3.0/Bardbarian-3.3.0-Windows-x64-Portable.zip) · [all downloads](https://github.com/Culdsteve/Bardbarian/releases/tag/v3.3.0)

The installer puts `Bardbarian.vst3` in `C:\Program Files\Common Files\VST3\` and adds the standalone app to the Start menu. It is not code-signed, so if SmartScreen warns, choose *More info → Run anyway*. The 3.3 update prompt is in [PROMPT.md](PROMPT.md) (3.2: [docs/PROMPT-3.2.md](docs/PROMPT-3.2.md), 3.1: [docs/PROMPT-3.1.md](docs/PROMPT-3.1.md), 3.0: [docs/PROMPT-3.0.md](docs/PROMPT-3.0.md)), and quick-start notes are in [packaging/README-Windows.txt](packaging/README-Windows.txt).

![Bardbarian 3.3, Bronze Age theme, with Bass and all four orchestra sections on](docs/img/tab0.png)

## What's new in 3.3

- **Strings, Woodwinds, Brass and Drums buttons.** A new **ORCHESTRA** row under the key / scale strip. Each button adds an orchestral part that follows the sequence: its melody, its chord progression and its metre. **Strings** are violins and low strings, **Woodwinds** flute and oboe, **Brass** horns, trumpets, trombones and tuba, and **Drums** orchestral percussion (gran cassa, snares, toms, cymbal, tam-tam) plus tuned timpani. Parts are drawn faintly in their section colours behind the notes, and they are rebuilt whenever the clip changes. They are deterministic and undoable.
- **Play-style dropdown per section.** The style decides the MIDI that is generated, **with no keyswitches**: note lengths and overlaps, timing, velocities, and the controller data a player would add.
  - **Strings:** Arco Legato, Spiccato, Pizzicato, Tremolo
  - **Woodwinds:** Legato Phrasing, Staccato, Trills & Ornaments
  - **Brass:** Fanfare, Legato Swells, Marcato Stabs
  - **Drums:** Battle Groove, Rolls: Note Repeat, Rolls: Held + CC1 Swell

  The generated performance data:
  - **CC1 / CC11** envelopes that peak mid-note or mid-phrase and taper before the note-off.
  - **CC2 / CC74** attacks in the first 50–150 ms (bow bite, tonguing, air).
  - **14-bit pitch bend** for delayed, slightly irregular vibrato and portamento slides, with the RPN bend range set.
  - **Legato** note-offs 10–30 ms after the next note-on.
  - **Spiccato** notes at 15–30 % of the step with velocities of 95–120.
  - **Breath and bow gaps** of 30–80 ms every couple of bars and after leaps.
  - **Pizzicato:** 50 ms notes, CC1 at zero, chords spread by ±10 ms.
  - **Woodwinds:** monophonic lines with accents on upward leaps.
  - **Brass:** pushed 15–40 ms early, with steep CC1 blooms.
  - **Drum rolls:** note-repeat streams with a crescendo, or one held note with a CC1 swell, with left / right hand velocity alternation.
- **Every section on its own MIDI channels.** Violins 2, low strings 3, flute 4, oboe 5, horns 6, trumpets 7, trombones 8, tuba 9, percussion 10 (GM drum keys) and timpani 11. The melody and bass stay on channel 1. The parts go to MIDI out and also play through Bardbarian's orchestra, which reads them like a sample library: slurs on legato overlaps, plucks at CC1 0, rolls on held drum notes with CC1.
- **One MIDI file per section.** MIDI export, drag-to-DAW, the pattern chain and Batch write `… - Name Strings.mid`, `… Woodwinds.mid`, `… Brass.mid` and `… Drums.mid` next to the melody (and bass) file. Each has a track per instrument with every CC and pitch-bend event. MP3 / WAV include the sections.
- **Audio examples:** an MP3 for each of the 13 play styles plus two full-orchestra demos, listed below.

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

## Audio & MIDI examples

Every example was generated and rendered by the plugin's own engine (`BardbarianRender demos`). The **MP3s are attached to the [v3.3.0 release](https://github.com/Culdsteve/Bardbarian/releases/tag/v3.3.0)** (the repository keeps only the MIDI). Demos 1–3 share a seed: the same horn call as an Intro, a Verse and a Chorus. Demo 13 chains them in the Patterns tab. Demos 14–28 show the 3.3 orchestra sections, one play style each, then the full orchestra. Open a section's MIDI file in a DAW to see its CC lanes and pitch bend.

| # | Generated name | Demo | Section | Instrument | Figure | Key & metre | BPM | Shows |
|---|---|---|---|---|---|---|---|---|
| 1 | **Forge of the Hammered Iron Steppe** | [Forge March: Intro](https://github.com/Culdsteve/Bardbarian/releases/download/v3.3.0/01-G-Natural-Minor-128bpm-Intro-Forge-of-the-Hammered-Iron-Steppe.mp3) · [MIDI](docs/audio/01-G-Natural-Minor-128bpm-Intro-Forge-of-the-Hammered-Iron-Steppe.mid) | Intro | Thunder Horns | Motif / Horn Call | G Natural Minor, 12/8+10/8 | 128 | Intro: sparse and soft over a low tonic pedal, growing |
| 2 | **Forge of the Hammered Iron Steppe** | [Forge March: Verse](https://github.com/Culdsteve/Bardbarian/releases/download/v3.3.0/02-G-Natural-Minor-128bpm-Verse-Forge-of-the-Hammered-Iron-Steppe.mp3) · [MIDI](docs/audio/02-G-Natural-Minor-128bpm-Verse-Forge-of-the-Hammered-Iron-Steppe.mid) | Verse | Thunder Horns | Motif / Horn Call | G Natural Minor, 12/8+10/8 | 128 | Verse: the horn call as written (same seed as the Intro) |
| 3 | **Forge of the Hammered Iron Steppe** | [Forge March: Chorus](https://github.com/Culdsteve/Bardbarian/releases/download/v3.3.0/03-G-Natural-Minor-128bpm-Chorus-Forge-of-the-Hammered-Iron-Steppe.mp3) · [MIDI](docs/audio/03-G-Natural-Minor-128bpm-Chorus-Forge-of-the-Hammered-Iron-Steppe.mid) | Chorus | Thunder Horns | Motif / Horn Call | G Natural Minor, 12/8+10/8 | 128 | Chorus: denser, louder, accents doubled an octave down |
| 4 | **Quarry Millstone** | [Wheel of Toil: Pre-Chorus](https://github.com/Culdsteve/Bardbarian/releases/download/v3.3.0/04-A-Natural-Minor-96bpm-PreChorus-Quarry-Millstone.mp3) · [MIDI](docs/audio/04-A-Natural-Minor-96bpm-PreChorus-Quarry-Millstone.mid) | Pre-Chorus | Grinding Wheel | Arp / Hammer & Anvil | A Natural Minor, 4/4 | 96 | Pre-Chorus: crescendo and a rising pickup |
| 5 | **The Venom Doom** | [Riders of Wrath: Bridge](https://github.com/Culdsteve/Bardbarian/releases/download/v3.3.0/05-D-Phrygian-100bpm-Bridge-The-Venom-Doom.mp3) · [MIDI](docs/audio/05-D-Phrygian-100bpm-Bridge-The-Venom-Doom.mid) | Bridge | Chant of Doom | Motif / Barked Chant | D Phrygian, 4/4+3/4 | 100 | Bridge: the chant over the relative-major side (i -> VI) |
| 6 | **Steel Fanfare of the Bronze Gate** | [Steel Fanfare: Climax](https://github.com/Culdsteve/Bardbarian/releases/download/v3.3.0/06-G-Natural-Minor-112bpm-Climax-Steel-Fanfare-of-the-Bronze-Gate.mp3) · [MIDI](docs/audio/06-G-Natural-Minor-112bpm-Climax-Steel-Fanfare-of-the-Bronze-Gate.mid) | Climax | Heroic Fanfare | Motif / Fanfare Call | G Natural Minor, 4/4 | 112 | Climax: everything marcato, top line doubled up |
| 7 | **Lonely Promise** | [Tender Oath: Breakdown](https://github.com/Culdsteve/Bardbarian/releases/download/v3.3.0/07-D-Dorian-62bpm-Breakdown-Lonely-Promise.mp3) · [MIDI](docs/audio/07-D-Dorian-62bpm-Breakdown-Lonely-Promise.mid) | Breakdown | Solo Oboe | Motif / Love Theme | D Dorian, 4/4 | 62 | Breakdown: stripped back, low and sustained |
| 8 | **Funeral Pyre: Funeral Barrow** | [Funeral Pyre: Ending](https://github.com/Culdsteve/Bardbarian/releases/download/v3.3.0/08-C-Natural-Minor-54bpm-Ending-Funeral-Pyre-Funeral-Barrow.mp3) · [MIDI](docs/audio/08-C-Natural-Minor-54bpm-Ending-Funeral-Pyre-Funeral-Barrow.mid) | Ending | Funeral Choir | Motif / Leitmotif A (Score) | C Natural Minor, 4/4 | 54 | Ending: broadens into a final fortissimo tonic chord |
| 9 | **The Red Battle** | [Hyborian Battle: Build-Up](https://github.com/Culdsteve/Bardbarian/releases/download/v3.3.0/09-E-Natural-Minor-150bpm-BuildUp-The-Red-Battle.mp3) · [MIDI](docs/audio/09-E-Natural-Minor-150bpm-BuildUp-The-Red-Battle.mid) | Build-Up | Battle Strings | Arp / Battle Ostinato | E Natural Minor, 7/8+9/8 | 150 | Build-Up: from almost nothing to a hammering roll |
| 10 | **Skirmish of the Thundering Red Plains** | [Hyborian Battle: Chorus](https://github.com/Culdsteve/Bardbarian/releases/download/v3.3.0/10-E-Natural-Minor-150bpm-Chorus-Skirmish-of-the-Thundering-Red-Plains.mp3) · [MIDI](docs/audio/10-E-Natural-Minor-150bpm-Chorus-Skirmish-of-the-Thundering-Red-Plains.mid) | Chorus | Marcato War Brass | Arp / Galloping Triplets | E Natural Minor, 7/8+9/8 | 150 | Chorus + Galloping Triplets on Marcato War Brass |
| 11 | **Forge March: Tempered March** | [Chord mode: power-chord stabs](https://github.com/Culdsteve/Bardbarian/releases/download/v3.3.0/11-G-Natural-Minor-128bpm-Chorus-Forge-March-Tempered-March.mp3) · [MIDI](docs/audio/11-G-Natural-Minor-128bpm-Chorus-Forge-March-Tempered-March.mid) | Chorus | Thunderous Tutti | Arp / Power Octaves (chord: Power (5th)) | G Natural Minor, 12/8+10/8 | 128 | Play As Chord (Power 5th) + tight Down strum |
| 12 | **Bone Altar Doom** | [Dies Irae: Verse](https://github.com/Culdsteve/Bardbarian/releases/download/v3.3.0/12-D-Phrygian-100bpm-Verse-Bone-Altar-Doom.mp3) · [MIDI](docs/audio/12-D-Phrygian-100bpm-Verse-Bone-Altar-Doom.mid) | Verse | Choir & Trombones | Motif / Dies Irae | D Phrygian, 4/4+3/4 | 100 | Motif / Dies Irae (the public-domain chant) |
| 13 | **Forge March Pattern Chain** | [Pattern chain: Intro, Verse, Chorus x2](https://github.com/Culdsteve/Bardbarian/releases/download/v3.3.0/13-G-Natural-Minor-128bpm-Forge-March-Pattern-Chain.mp3) · [MIDI](docs/audio/13-G-Natural-Minor-128bpm-Forge-March-Pattern-Chain.mid) | Intro → Verse → Chorus ×2 | Thunder Horns | Motif / Horn Call | G Natural Minor, 12/8+10/8 | 128 | Demos 1–3 chained in the Patterns tab and exported as one file |

### Orchestra sections and play styles (3.3)

Each demo is the generated sequence on its instrument plus one orchestral section in one play style (the section's MIDI file is next to it: open it in any DAW to see the CC1 / CC11 / CC2 / CC74 curves, pitch bend and timing).

| # | Demo | Section | Play style | Sequence | Key & metre | BPM | Shows |
|---|---|---|---|---|---|---|---|
| 14 | [Strings: Arco Legato](https://github.com/Culdsteve/Bardbarian/releases/download/v3.3.0/14-Orchestra-Strings-Arco-Legato.mp3) · [MIDI](docs/audio/14-Orchestra-Strings-Arco-Legato.mid) · [Strings](docs/audio/14-Orchestra-Strings-Arco-Legato-Strings.mid) | Strings | Arco Legato | **Distant Memory** on Solo Oboe | D Dorian, 4/4 | 62 | Legato overlaps 10-30 ms, bow-change gaps, delayed pitch-bend vibrato, CC1 arcs, CC74 bow bite |
| 15 | [Strings: Spiccato](https://github.com/Culdsteve/Bardbarian/releases/download/v3.3.0/15-Orchestra-Strings-Spiccato.mp3) · [MIDI](docs/audio/15-Orchestra-Strings-Spiccato.mid) · [Strings](docs/audio/15-Orchestra-Strings-Spiccato-Strings.mid) | Strings | Spiccato | **Bronze Forge** on Thunder Horns | G Natural Minor, 12/8+10/8 | 128 | Bouncing eighths at 15-30 % length, velocity 95-120, CC74 bite on every stroke |
| 16 | [Strings: Pizzicato](https://github.com/Culdsteve/Bardbarian/releases/download/v3.3.0/16-Orchestra-Strings-Pizzicato.mp3) · [MIDI](docs/audio/16-Orchestra-Strings-Pizzicato.mid) · [Strings](docs/audio/16-Orchestra-Strings-Pizzicato-Strings.mid) | Strings | Pizzicato | **Distant Memory** on Solo Oboe | D Dorian, 4/4 | 62 | 50 ms plucks, CC1 at zero (no swells), +/-10 ms spread across each chord |
| 17 | [Strings: Tremolo](https://github.com/Culdsteve/Bardbarian/releases/download/v3.3.0/17-Orchestra-Strings-Tremolo.mp3) · [MIDI](docs/audio/17-Orchestra-Strings-Tremolo.mid) · [Strings](docs/audio/17-Orchestra-Strings-Tremolo-Strings.mid) | Strings | Tremolo | **The Black Riders** on Chant of Doom | D Phrygian, 4/4+3/4 | 100 | 32nd-note bowed tremolo with an fp-crescendo on CC1 |
| 18 | [Woodwinds: Legato Phrasing](https://github.com/Culdsteve/Bardbarian/releases/download/v3.3.0/18-Orchestra-Woodwinds-Legato-Phrasing.mp3) · [MIDI](docs/audio/18-Orchestra-Woodwinds-Legato-Phrasing.mid) · [Woodwinds](docs/audio/18-Orchestra-Woodwinds-Legato-Phrasing-Woodwinds.mid) | Woodwinds | Legato Phrasing | **Distant Memory** on Solo Oboe | D Dorian, 4/4 | 62 | Monophonic flute + oboe, breaths every two bars and after leaps, CC2 / CC11 swells, leap accents |
| 19 | [Woodwinds: Staccato](https://github.com/Culdsteve/Bardbarian/releases/download/v3.3.0/19-Orchestra-Woodwinds-Staccato.mp3) · [MIDI](docs/audio/19-Orchestra-Woodwinds-Staccato.mid) · [Woodwinds](docs/audio/19-Orchestra-Woodwinds-Staccato-Woodwinds.mid) | Woodwinds | Staccato | **Quarry Labour** on Grinding Wheel | A Natural Minor, 4/4 | 96 | Re-tongued eighths at 25-35 % length with CC2 tonguing spikes |
| 20 | [Woodwinds: Trills & Ornaments](https://github.com/Culdsteve/Bardbarian/releases/download/v3.3.0/20-Orchestra-Woodwinds-Trills-Ornaments.mp3) · [MIDI](docs/audio/20-Orchestra-Woodwinds-Trills-Ornaments.mid) · [Woodwinds](docs/audio/20-Orchestra-Woodwinds-Trills-Ornaments-Woodwinds.mid) | Woodwinds | Trills & Ornaments | **Gentle Love Theme** on Solo Oboe | D Dorian, 4/4 | 62 | Trills, turns and grace notes on the long melody notes |
| 21 | [Brass: Fanfare](https://github.com/Culdsteve/Bardbarian/releases/download/v3.3.0/21-Orchestra-Brass-Fanfare.mp3) · [MIDI](docs/audio/21-Orchestra-Brass-Fanfare.mid) · [Brass](docs/audio/21-Orchestra-Brass-Fanfare-Brass.mid) | Brass | Fanfare | **Steel Fanfare of the Bronze Gate** on Heroic Fanfare | G Natural Minor, 4/4 | 112 | Trumpets on the tune, horns in thirds, low-brass stabs: note-ons 15-40 ms early, steep CC1 blooms |
| 22 | [Brass: Legato Swells](https://github.com/Culdsteve/Bardbarian/releases/download/v3.3.0/22-Orchestra-Brass-Legato-Swells.mp3) · [MIDI](docs/audio/22-Orchestra-Brass-Legato-Swells.mid) · [Brass](docs/audio/22-Orchestra-Brass-Legato-Swells-Brass.mid) | Brass | Legato Swells | **Funeral Pyre: Fallen Burial** on Funeral Choir | C Natural Minor, 4/4 | 54 | Chord pads with CC1 / CC11 swells, slurred voice leading |
| 23 | [Brass: Marcato Stabs](https://github.com/Culdsteve/Bardbarian/releases/download/v3.3.0/23-Orchestra-Brass-Marcato-Stabs.mp3) · [MIDI](docs/audio/23-Orchestra-Brass-Marcato-Stabs.mid) · [Brass](docs/audio/23-Orchestra-Brass-Marcato-Stabs-Brass.mid) | Brass | Marcato Stabs | **Skirmish of the Thundering Red Plains** on Battle Strings | E Natural Minor, 7/8+9/8 | 150 | Short stabs at velocity 112-127 with a CC1 snap, triplet pickups in the trombones |
| 24 | [Drums: Battle Groove](https://github.com/Culdsteve/Bardbarian/releases/download/v3.3.0/24-Orchestra-Drums-Battle-Groove.mp3) · [MIDI](docs/audio/24-Orchestra-Drums-Battle-Groove.mid) · [Drums](docs/audio/24-Orchestra-Drums-Battle-Groove-Drums.mid) | Drums | Battle Groove | **Skirmish of the Thundering Red Plains** on Battle Strings | E Natural Minor, 7/8+9/8 | 150 | Gran cassa, snare backbeats with ghost notes, toms, tuned timpani, L/R hand velocities |
| 25 | [Drums: Rolls (Note Repeat)](https://github.com/Culdsteve/Bardbarian/releases/download/v3.3.0/25-Orchestra-Drums-Rolls-Note-Repeat.mp3) · [MIDI](docs/audio/25-Orchestra-Drums-Rolls-Note-Repeat.mid) · [Drums](docs/audio/25-Orchestra-Drums-Rolls-Note-Repeat-Drums.mid) | Drums | Rolls: Note Repeat | **Tempered Smithy** on Thunder Horns | G Natural Minor, 12/8+10/8 | 128 | Rolls as note-repeat streams with a crescendo velocity curve |
| 26 | [Drums: Rolls (Held + CC1)](https://github.com/Culdsteve/Bardbarian/releases/download/v3.3.0/26-Orchestra-Drums-Rolls-Held-CC1.mp3) · [MIDI](docs/audio/26-Orchestra-Drums-Rolls-Held-CC1.mid) · [Drums](docs/audio/26-Orchestra-Drums-Rolls-Held-CC1-Drums.mid) | Drums | Rolls: Held + CC1 Swell | **Tempered Smithy** on Thunder Horns | G Natural Minor, 12/8+10/8 | 128 | Rolls as one held note with a CC1 swell (the orchestra re-strikes it as a roll) |
| 27 | [Full Orchestra](https://github.com/Culdsteve/Bardbarian/releases/download/v3.3.0/27-Orchestra-Full-Orchestra.mp3) · [MIDI](docs/audio/27-Orchestra-Full-Orchestra.mid) · [Bass](docs/audio/27-Orchestra-Full-Orchestra-Bass.mid) · [Strings](docs/audio/27-Orchestra-Full-Orchestra-Strings.mid) · [Woodwinds](docs/audio/27-Orchestra-Full-Orchestra-Woodwinds.mid) · [Brass](docs/audio/27-Orchestra-Full-Orchestra-Brass.mid) · [Drums](docs/audio/27-Orchestra-Full-Orchestra-Drums.mid) | Strings + Woodwinds + Brass + Drums | Arco Legato, Legato Phrasing, Fanfare, Battle Groove | **Forge of the Hammered Iron Steppe** on Thunder Horns | G Natural Minor, 12/8+10/8 | 128 | Strings + Woodwinds + Brass + Drums + Bass, all following the same sequence |
| 28 | [Full Orchestra: Pizzicato & Marcato](https://github.com/Culdsteve/Bardbarian/releases/download/v3.3.0/28-Orchestra-Full-Orchestra-Pizzicato-Marcato.mp3) · [MIDI](docs/audio/28-Orchestra-Full-Orchestra-Pizzicato-Marcato.mid) · [Bass](docs/audio/28-Orchestra-Full-Orchestra-Pizzicato-Marcato-Bass.mid) · [Strings](docs/audio/28-Orchestra-Full-Orchestra-Pizzicato-Marcato-Strings.mid) · [Woodwinds](docs/audio/28-Orchestra-Full-Orchestra-Pizzicato-Marcato-Woodwinds.mid) · [Brass](docs/audio/28-Orchestra-Full-Orchestra-Pizzicato-Marcato-Brass.mid) · [Drums](docs/audio/28-Orchestra-Full-Orchestra-Pizzicato-Marcato-Drums.mid) | Strings + Woodwinds + Brass + Drums | Pizzicato, Staccato, Marcato Stabs, Rolls: Note Repeat | **Onslaught of the Wild Burning Village** on Battle Strings | E Natural Minor, 7/8+9/8 | 150 | Pizzicato strings, staccato winds, marcato brass, note-repeat rolls |

## Building

```bat
:: Windows (Visual Studio 2022)
cmake -S . -B build -G "Visual Studio 17 2022" -A x64 -DBARD_BUILD_RENDER_TOOL=ON
cmake --build build --config Release
build\BardbarianRender_artefacts\Release\BardbarianRender.exe --selftest
:: build\Bardbarian_artefacts\Release\VST3\Bardbarian.vst3 and ...\Standalone\Bardbarian.exe
```

On Linux, build with `-G Ninja` and the JUCE Linux dependencies (see the CI workflow). `BardbarianRender demos` renders the demos (MP3 + MIDI) into `demos/`.

## Source layout

```
Source/PluginProcessor.*        track, chain player, sagas, sections, state, MIDI out
Source/PluginEditor.*           main window (generator, performance, toolbar, context row, tabs)
Source/GUI/                     piano roll, Synth / FX / Mixer / Patterns / VST3 / Batch tabs, themes
Source/Engine/Generator.*       sagas, song sections, arp & motif styles, rests, loop end
Source/Engine/Composer.*        Bardbarian composer (leitmotifs and score parts for the generator)
Source/Engine/OrchestraEngine.* hybrid orchestral synth (11 instruments, hall, limiter)
Source/Engine/HybridSynth.*     the orchestral section (3 layers + character knobs)
Source/Engine/Orchestrator.*    3.3 Strings / Woodwinds / Brass / Drums parts and their play styles
Source/Engine/PartsSynth.*      plays the parts through the orchestra (legato, pizzicato, rolls)
Source/Engine/SynthPresets.*    the 32 orchestra presets and random preset generator
Source/Engine/NameGenerator.*   Bardbarian song names
Source/Engine/FxChain.*, Mixer.* FX and mastering chain
Tools/RenderDemos.cpp           self-test and demo renderer
ThirdParty/shine                MP3 encoder (LGPL)
```

## License

See [LICENSE](LICENSE). The shine MP3 encoder is LGPL v2 ([ThirdParty/shine/COPYING](ThirdParty/shine/COPYING)).
