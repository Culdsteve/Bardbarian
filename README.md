# Bardbarian 3.5

**Epic barbarian arp & motif generator.** Bardbarian 3 is a Windows VST3 instrument and standalone app, and the *Arpventcha Bardbarian edition*. It has Arpventcha's whole workflow: generator with song sections, piano roll, chord-play, recording, a playable Patterns chain, VST3 hosting, Mixer and Batch export. All of it now drives Bardbarian's sample-free orchestra: **thunderous brass and horn sections, timpani, strings and choir** for epic and battle music.

### ⬇️ [Download for Windows (installer)](https://github.com/Culdsteve/Bardbarian/releases/download/v3.5.0/Bardbarian-3.5.0-Windows-x64-Setup-unsigned.exe) · [portable zip](https://github.com/Culdsteve/Bardbarian/releases/download/v3.5.0/Bardbarian-3.5.0-Windows-x64-Portable.zip)
### 🍎 [Download for macOS (Universal: Apple silicon + Intel, VST3 / AU / app)](https://github.com/Culdsteve/Bardbarian/releases/download/v3.5.0/Bardbarian-3.5.0-macOS-Universal-unsigned.pkg) · [all downloads](https://github.com/Culdsteve/Bardbarian/releases/tag/v3.5.0)

The installer puts `Bardbarian.vst3` in `C:\Program Files\Common Files\VST3\` and adds the standalone app to the Start menu. It is not code-signed, so if SmartScreen warns, choose *More info → Run anyway*. The 3.5 update prompt is in [PROMPT.md](PROMPT.md) (3.4: [docs/PROMPT-3.4.md](docs/PROMPT-3.4.md), 3.3: [docs/PROMPT-3.3.md](docs/PROMPT-3.3.md), 3.2: [docs/PROMPT-3.2.md](docs/PROMPT-3.2.md), 3.1: [docs/PROMPT-3.1.md](docs/PROMPT-3.1.md), 3.0: [docs/PROMPT-3.0.md](docs/PROMPT-3.0.md)), and quick-start notes are in [packaging/README-Windows.txt](packaging/README-Windows.txt).

**macOS:** the `.pkg` installs `Bardbarian.vst3` to `/Library/Audio/Plug-Ins/VST3`, `Bardbarian.component` (Audio Unit) to `/Library/Audio/Plug-Ins/Components`, the app to `/Applications` and the demo MIDI to `/Users/Shared/Bardbarian`. It runs natively on Apple silicon and Intel Macs, macOS 10.13 or later. It is not notarized, so the first time macOS says it "cannot verify" it: right-click (Control-click) the `.pkg` and choose *Open*, or open *System Settings → Privacy & Security* and click *Open Anyway*.

![Bardbarian 3.4, Bronze Age theme](docs/img/tab0.png)

## Bardbarian Web

Bardbarian also runs in the browser, on a phone or a computer: https://culdsteve.github.io/Bardbarian/
(the same engine compiled to WebAssembly, with a counter melody, Song mode, 152 orchestral presets and
share by text message). See [Web/README.md](Web/README.md).

## What's new in 3.5

- **Three new generator modes** in the mode dropdown: **Arpeggio, Motif, Theme, Groove, Phrase**.
  - **Theme** writes a melody in a **mood**, chosen in the dropdown below:
    - **Battle:** a fanfare that climbs in fourths and fifths on dotted, martial rhythms over a driving ostinato.
    - **Respite:** a slow, legato campfire rest over a warm chord.
    - **Noble:** stately long notes arching upward over horn-like open fifths.
    - A one-bar idea is stated and developed as A A′ B A″, ending on a cadence.
    - Picking a mood also sets its scale, tempo and chord progression, unless they are locked.
    - Export names carry the mood, for example `E Natural Minor 126bpm Verse Battle - Name`.
  - **Groove** plays a one-bar riff on each chord's root, with a fill into every 4th bar. The grooves are War March, Gallop Groove, Shield Stomp, Tavern Jig, Siege Engine and Forge Hammer.
  - **Phrase** writes whole melodic sentences that end on a held chord tone. The styles are Herald's Call, Bard's Verse, Oath, Lament, Rallying Cry and Saga Line.
  - The dice now pick among all five modes. Sagas, sections, bass, drums, bar select and inversions all work with the new modes.
- **Random Preset** button with a lock, in the **Instrument (VST3)** tab:
  - The button loads a random preset of the loaded VST3 instrument. It picks one of the plugin's own programs, or a `.vstpreset` file from the standard VST3 preset folders.
  - While the lock is **open**, every roll of the **big dice** also picks a random VST3 preset, and the status line names it.
  - **Close** the lock to keep the current preset.
![Theme mode with the Battle mood](docs/img/theme-moods.png)
![Instrument (VST3) tab: Random Preset with its lock](docs/img/vst-random-preset.png)

- New audio examples, all with bass and battle drums:
  - Demos 23–25: the Battle, Respite and Noble themes.
  - Demo 26: a Gallop Groove.
  - Demo 27: a Herald's Call phrase.

## What's new in 3.4

- **Inversion.** An **Inversion** button in the toolbar, right after **Scatter**. Bar 1 is the model: every other bar plays **bar 1's figure** (same rhythm, lengths and velocities) on **its own chord** from the progression lane, in a **random inversion**: root position, 1st inversion (the chord's root moves up an octave, so the third is lowest) or 2nd inversion (root and third up, so the fifth is lowest). Neighbouring bars never get the same inversion, every click rolls new ones, and the status line says which bar got which. Everything stays in the mode and in bar 1's register, and the bass and drums follow. It is undoable.
- With a bar selected (**Bar select**), only that bar is rewritten; with bar 1 selected, bar 1 itself gets a 1st or 2nd inversion of its own chord.
- New audio example (demo 22): a Steel Fanfare Verse as generated, then after the Inversion button.

## What's new in 3.3

- **Battle drums.** A **Drums** button in the toolbar, next to **Bass**, adds battle drums and battle percussion that match the generated MIDI. They play on the orchestra's own synthesized percussion: gran cassa, four toms, tenor drum, snare and accented snare, suspended cymbal, tam-tam and two anvils.
  - **One groove per saga**, built on the clip's metric groups (3+3+2+2+2 | 3+3+2+2 in 12/8 + 10/8 …). *Forge March* is a war march (gran cassa and tenor drum on the groups, snare pick-ups, anvil). *Wheel of Toil* is a driving anvil ostinato. *Riders of Wrath* is slow doom on gran cassa, tam-tam and low toms. *Steel Fanfare* has snare rolls into the downbeats and cymbal crashes. *Tender Oath* is a soft, sparse low tom. *Funeral Pyre* is a funeral toll. *Hyborian Battle* has taiko-style toms on the melody and accented snares.
  - **Shaped by the section.** The Intro crescendos and the Pre-Chorus ends on a tom fill. The Chorus adds snares and a cymbal on every bar, the Bridge goes half-time and the Breakdown is almost silent. The Build-Up is a snare roll that gets denser and louder, the Climax plays everything, and the Ending closes on one huge gran cassa + cymbal + tam-tam hit.
  - **Shaped by the melody.** Toms land on the melody's strong onsets, and a sparse melody thins the groove.
  - Drums are a separate track, drawn as a **drum strip** in their own colour at the bottom of the sequencer. They always play on the built-in percussion (also with a hosted VST3) on **MIDI channel 10**, and are never chorded, transposed or recorded. MIDI export writes them to a **third file** with **Drums** after the name, e.g. `G Natural Minor 128bpm Chorus - Name Drums.mid`; MP3 / WAV include them. Drums on/off is saved in generator templates.
- **Bar select.** A **Bar** button next to **Clear** (or double-click a bar number in the ruler) picks one bar. **While a bar is selected, only that bar changes.** The dice, knobs, New, Variation and the note tools (Quantize, Humanize, Lengths, Slide, Scatter, arrows, octave, velocity / gate dice, Note length, Select All, Clear) act on that bar, and its bass and drums are re-generated with it. The other bars are dimmed and keep their notes exactly. The dice don't change the clip's saga, key, metre, tempo, progression or length while a bar is selected.
- **Audio examples are back** as release downloads: every build renders all demos with the real engine and attaches the MP3s and MIDI to the release. They are not stored in the repository. See the table below.

![Drums and bar select: bar 3 selected, the drum strip at the bottom](docs/img/drums-bar-select.png)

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

## Audio examples

Each example is one song section, generated and rendered by the plugin's engine. Click a demo name to play or download its MP3. The audio is attached to the [v3.5.0 release](https://github.com/Culdsteve/Bardbarian/releases/tag/v3.5.0) and is not stored in the repository; the MIDI files are in [`docs/audio`](docs/audio). Demos 1–3 share a seed: the same horn call as an Intro, a Verse and a Chorus. Demo 13 chains them in the Patterns tab. Demos 14–20 play **every saga with battle drums** (and bass), each in a different section, with separate `-Bass.mid` and `-Drums.mid` files. Demo 21 is **bar select**: a Forge March Verse, then the same clip with only bar 3 re-rolled by the dice. Demo 22 is the **Inversion** button: a Steel Fanfare Verse, then the same clip after one click. Demos 23–25 are the 3.5 **Theme** moods (Battle, Respite, Noble), demo 26 a **Groove** and demo 27 a **Phrase**, all with bass and battle drums.

| # | Generated name | Demo | Section | Instrument | Figure | Key & metre | BPM | Shows |
|---|---|---|---|---|---|---|---|---|
| 1 | **Forge of the Hammered Iron Steppe** | 🔊 [Forge March: Intro](https://github.com/Culdsteve/Bardbarian/releases/download/v3.5.0/01-G-Natural-Minor-128bpm-Intro-Forge-of-the-Hammered-Iron-Steppe.mp3) · [MIDI](docs/audio/01-G-Natural-Minor-128bpm-Intro-Forge-of-the-Hammered-Iron-Steppe.mid) | Intro | Thunder Horns | Motif / Horn Call | G Natural Minor, 12/8+10/8 | 128 | Intro: sparse and soft over a low tonic pedal, growing |
| 2 | **Forge of the Hammered Iron Steppe** | 🔊 [Forge March: Verse](https://github.com/Culdsteve/Bardbarian/releases/download/v3.5.0/02-G-Natural-Minor-128bpm-Verse-Forge-of-the-Hammered-Iron-Steppe.mp3) · [MIDI](docs/audio/02-G-Natural-Minor-128bpm-Verse-Forge-of-the-Hammered-Iron-Steppe.mid) | Verse | Thunder Horns | Motif / Horn Call | G Natural Minor, 12/8+10/8 | 128 | Verse: the horn call as written (same seed as the Intro) |
| 3 | **Forge of the Hammered Iron Steppe** | 🔊 [Forge March: Chorus](https://github.com/Culdsteve/Bardbarian/releases/download/v3.5.0/03-G-Natural-Minor-128bpm-Chorus-Forge-of-the-Hammered-Iron-Steppe.mp3) · [MIDI](docs/audio/03-G-Natural-Minor-128bpm-Chorus-Forge-of-the-Hammered-Iron-Steppe.mid) | Chorus | Thunder Horns | Motif / Horn Call | G Natural Minor, 12/8+10/8 | 128 | Chorus: denser, louder, accents doubled an octave down |
| 4 | **Quarry Millstone** | 🔊 [Wheel of Toil: Pre-Chorus](https://github.com/Culdsteve/Bardbarian/releases/download/v3.5.0/04-A-Natural-Minor-96bpm-PreChorus-Quarry-Millstone.mp3) · [MIDI](docs/audio/04-A-Natural-Minor-96bpm-PreChorus-Quarry-Millstone.mid) | Pre-Chorus | Grinding Wheel | Arp / Hammer & Anvil | A Natural Minor, 4/4 | 96 | Pre-Chorus: crescendo and a rising pickup |
| 5 | **The Venom Doom** | 🔊 [Riders of Wrath: Bridge](https://github.com/Culdsteve/Bardbarian/releases/download/v3.5.0/05-D-Phrygian-100bpm-Bridge-The-Venom-Doom.mp3) · [MIDI](docs/audio/05-D-Phrygian-100bpm-Bridge-The-Venom-Doom.mid) | Bridge | Chant of Doom | Motif / Barked Chant | D Phrygian, 4/4+3/4 | 100 | Bridge: the chant over the relative-major side (i -> VI) |
| 6 | **Steel Fanfare of the Bronze Gate** | 🔊 [Steel Fanfare: Climax](https://github.com/Culdsteve/Bardbarian/releases/download/v3.5.0/06-G-Natural-Minor-112bpm-Climax-Steel-Fanfare-of-the-Bronze-Gate.mp3) · [MIDI](docs/audio/06-G-Natural-Minor-112bpm-Climax-Steel-Fanfare-of-the-Bronze-Gate.mid) | Climax | Heroic Fanfare | Motif / Fanfare Call | G Natural Minor, 4/4 | 112 | Climax: everything marcato, top line doubled up |
| 7 | **Lonely Promise** | 🔊 [Tender Oath: Breakdown](https://github.com/Culdsteve/Bardbarian/releases/download/v3.5.0/07-D-Dorian-62bpm-Breakdown-Lonely-Promise.mp3) · [MIDI](docs/audio/07-D-Dorian-62bpm-Breakdown-Lonely-Promise.mid) | Breakdown | Solo Oboe | Motif / Love Theme | D Dorian, 4/4 | 62 | Breakdown: stripped back, low and sustained |
| 8 | **Funeral Pyre: Funeral Barrow** | 🔊 [Funeral Pyre: Ending](https://github.com/Culdsteve/Bardbarian/releases/download/v3.5.0/08-C-Natural-Minor-54bpm-Ending-Funeral-Pyre-Funeral-Barrow.mp3) · [MIDI](docs/audio/08-C-Natural-Minor-54bpm-Ending-Funeral-Pyre-Funeral-Barrow.mid) | Ending | Funeral Choir | Motif / Leitmotif A (Score) | C Natural Minor, 4/4 | 54 | Ending: broadens into a final fortissimo tonic chord |
| 9 | **The Red Battle** | 🔊 [Hyborian Battle: Build-Up](https://github.com/Culdsteve/Bardbarian/releases/download/v3.5.0/09-E-Natural-Minor-150bpm-BuildUp-The-Red-Battle.mp3) · [MIDI](docs/audio/09-E-Natural-Minor-150bpm-BuildUp-The-Red-Battle.mid) | Build-Up | Battle Strings | Arp / Battle Ostinato | E Natural Minor, 7/8+9/8 | 150 | Build-Up: from almost nothing to a hammering roll |
| 10 | **Skirmish of the Thundering Red Plains** | 🔊 [Hyborian Battle: Chorus](https://github.com/Culdsteve/Bardbarian/releases/download/v3.5.0/10-E-Natural-Minor-150bpm-Chorus-Skirmish-of-the-Thundering-Red-Plains.mp3) · [MIDI](docs/audio/10-E-Natural-Minor-150bpm-Chorus-Skirmish-of-the-Thundering-Red-Plains.mid) | Chorus | Marcato War Brass | Arp / Galloping Triplets | E Natural Minor, 7/8+9/8 | 150 | Chorus + Galloping Triplets on Marcato War Brass |
| 11 | **Forge March: Tempered March** | 🔊 [Chord mode: power-chord stabs](https://github.com/Culdsteve/Bardbarian/releases/download/v3.5.0/11-G-Natural-Minor-128bpm-Chorus-Forge-March-Tempered-March.mp3) · [MIDI](docs/audio/11-G-Natural-Minor-128bpm-Chorus-Forge-March-Tempered-March.mid) | Chorus | Thunderous Tutti | Arp / Power Octaves (chord: Power (5th)) | G Natural Minor, 12/8+10/8 | 128 | Play As Chord (Power 5th) + tight Down strum |
| 12 | **Bone Altar Doom** | 🔊 [Dies Irae: Verse](https://github.com/Culdsteve/Bardbarian/releases/download/v3.5.0/12-D-Phrygian-100bpm-Verse-Bone-Altar-Doom.mp3) · [MIDI](docs/audio/12-D-Phrygian-100bpm-Verse-Bone-Altar-Doom.mid) | Verse | Choir & Trombones | Motif / Dies Irae | D Phrygian, 4/4+3/4 | 100 | Motif / Dies Irae (the public-domain chant) |
| 13 | **Forge March Pattern Chain** | 🔊 [Pattern chain: Intro, Verse, Chorus x2](https://github.com/Culdsteve/Bardbarian/releases/download/v3.5.0/13-G-Natural-Minor-128bpm-Forge-March-Pattern-Chain.mp3) · [MIDI](docs/audio/13-G-Natural-Minor-128bpm-Forge-March-Pattern-Chain.mid) | Intro → Verse → Chorus ×2 | Thunder Horns | Motif / Horn Call | G Natural Minor, 12/8+10/8 | 128 | Demos 1–3 chained in the Patterns tab and exported as one file |
| 14 | **Bronze Gate March** | 🔊 [Forge March + drums: Chorus](https://github.com/Culdsteve/Bardbarian/releases/download/v3.5.0/14-G-Natural-Minor-128bpm-Chorus-Bronze-Gate-March.mp3) · [MIDI](docs/audio/14-G-Natural-Minor-128bpm-Chorus-Bronze-Gate-March.mid) · [Bass MIDI](docs/audio/14-G-Natural-Minor-128bpm-Chorus-Bronze-Gate-March-Bass.mid) · [Drums MIDI](docs/audio/14-G-Natural-Minor-128bpm-Chorus-Bronze-Gate-March-Drums.mid) | Chorus | Thunder Horns | Motif / Horn Call | G Natural Minor, 12/8+10/8 | 128 | Drums: war march (gran cassa + tenor drum on 3+3+2+2+2, snare pick-ups, anvil) + Chorus snares and cymbals, + Bass |
| 15 | **Slave Pits Millstone** | 🔊 [Wheel of Toil + drums: Verse](https://github.com/Culdsteve/Bardbarian/releases/download/v3.5.0/15-A-Natural-Minor-96bpm-Verse-Slave-Pits-Millstone.mp3) · [MIDI](docs/audio/15-A-Natural-Minor-96bpm-Verse-Slave-Pits-Millstone.mid) · [Bass MIDI](docs/audio/15-A-Natural-Minor-96bpm-Verse-Slave-Pits-Millstone-Bass.mid) · [Drums MIDI](docs/audio/15-A-Natural-Minor-96bpm-Verse-Slave-Pits-Millstone-Drums.mid) | Verse | Grinding Wheel | Arp / Hammer & Anvil | A Natural Minor, 4/4 | 96 | Drums: driving anvil ostinato over gran cassa, + Bass |
| 16 | **Ashen Road Doom** | 🔊 [Riders of Wrath + drums: Intro](https://github.com/Culdsteve/Bardbarian/releases/download/v3.5.0/16-D-Phrygian-100bpm-Intro-Ashen-Road-Doom.mp3) · [MIDI](docs/audio/16-D-Phrygian-100bpm-Intro-Ashen-Road-Doom.mid) · [Bass MIDI](docs/audio/16-D-Phrygian-100bpm-Intro-Ashen-Road-Doom-Bass.mid) · [Drums MIDI](docs/audio/16-D-Phrygian-100bpm-Intro-Ashen-Road-Doom-Drums.mid) | Intro | Chant of Doom | Motif / Barked Chant | D Phrygian, 4/4+3/4 | 100 | Drums: slow doom (gran cassa, tam-tam, low toms), Intro crescendo, + Bass |
| 17 | **Sunlit Walls Fanfare** | 🔊 [Steel Fanfare + drums: Build-Up](https://github.com/Culdsteve/Bardbarian/releases/download/v3.5.0/17-G-Natural-Minor-112bpm-BuildUp-Sunlit-Walls-Fanfare.mp3) · [MIDI](docs/audio/17-G-Natural-Minor-112bpm-BuildUp-Sunlit-Walls-Fanfare.mid) · [Bass MIDI](docs/audio/17-G-Natural-Minor-112bpm-BuildUp-Sunlit-Walls-Fanfare-Bass.mid) · [Drums MIDI](docs/audio/17-G-Natural-Minor-112bpm-BuildUp-Sunlit-Walls-Fanfare-Drums.mid) | Build-Up | Heroic Fanfare | Motif / Fanfare Call | G Natural Minor, 4/4 | 112 | Drums: Build-Up snare roll, denser and louder to the cymbal, + Bass |
| 18 | **Northern Hearth Promise** | 🔊 [Tender Oath + drums: Verse](https://github.com/Culdsteve/Bardbarian/releases/download/v3.5.0/18-D-Dorian-62bpm-Verse-Northern-Hearth-Promise.mp3) · [MIDI](docs/audio/18-D-Dorian-62bpm-Verse-Northern-Hearth-Promise.mid) · [Bass MIDI](docs/audio/18-D-Dorian-62bpm-Verse-Northern-Hearth-Promise-Bass.mid) · [Drums MIDI](docs/audio/18-D-Dorian-62bpm-Verse-Northern-Hearth-Promise-Drums.mid) | Verse | Solo Oboe | Motif / Love Theme | D Dorian, 4/4 | 62 | Drums: very soft, sparse low tom, + Bass |
| 19 | **Grey Shore Barrow** | 🔊 [Funeral Pyre + drums: Ending](https://github.com/Culdsteve/Bardbarian/releases/download/v3.5.0/19-C-Natural-Minor-54bpm-Ending-Grey-Shore-Barrow.mp3) · [MIDI](docs/audio/19-C-Natural-Minor-54bpm-Ending-Grey-Shore-Barrow.mid) · [Bass MIDI](docs/audio/19-C-Natural-Minor-54bpm-Ending-Grey-Shore-Barrow-Bass.mid) · [Drums MIDI](docs/audio/19-C-Natural-Minor-54bpm-Ending-Grey-Shore-Barrow-Drums.mid) | Ending | Funeral Choir | Motif / Leitmotif A (Score) | C Natural Minor, 4/4 | 54 | Drums: funeral toll, closing on one huge gran cassa + cymbal + tam-tam hit, + Bass |
| 20 | **Red Plains Battle** | 🔊 [Hyborian Battle + drums: Climax](https://github.com/Culdsteve/Bardbarian/releases/download/v3.5.0/20-E-Natural-Minor-150bpm-Climax-Red-Plains-Battle.mp3) · [MIDI](docs/audio/20-E-Natural-Minor-150bpm-Climax-Red-Plains-Battle.mid) · [Bass MIDI](docs/audio/20-E-Natural-Minor-150bpm-Climax-Red-Plains-Battle-Bass.mid) · [Drums MIDI](docs/audio/20-E-Natural-Minor-150bpm-Climax-Red-Plains-Battle-Drums.mid) | Climax | Battle Strings | Arp / Battle Ostinato | E Natural Minor, 7/8+9/8 | 150 | Drums: taiko toms on the melody, accented snares, Climax everything, + Bass |
| 21 | **Smith's Hollow Iron Oath** | 🔊 [Bar select: bar 3 re-rolled](https://github.com/Culdsteve/Bardbarian/releases/download/v3.5.0/21-G-Natural-Minor-128bpm-Verse-Smiths-Hollow-Iron-Oath.mp3) · [MIDI](docs/audio/21-G-Natural-Minor-128bpm-Verse-Smiths-Hollow-Iron-Oath.mid) · [Bass MIDI](docs/audio/21-G-Natural-Minor-128bpm-Verse-Smiths-Hollow-Iron-Oath-Bass.mid) · [Drums MIDI](docs/audio/21-G-Natural-Minor-128bpm-Verse-Smiths-Hollow-Iron-Oath-Drums.mid) | Verse | Thunder Horns | Motif / Horn Call | G Natural Minor, 12/8+10/8 | 128 | Bar select: the Forge March Verse with only bar 3 re-generated by the dice (melody, bass and drums); bars 1, 2, 4 unchanged |
| 22 | **High Citadel Triumph (inversions)** | 🔊 [Inversion button](https://github.com/Culdsteve/Bardbarian/releases/download/v3.5.0/22-G-Natural-Minor-112bpm-Verse-High-Citadel-Triumph-inversions.mp3) · [MIDI](docs/audio/22-G-Natural-Minor-112bpm-Verse-High-Citadel-Triumph-inversions.mid) · [Bass MIDI](docs/audio/22-G-Natural-Minor-112bpm-Verse-High-Citadel-Triumph-inversions-Bass.mid) · [Drums MIDI](docs/audio/22-G-Natural-Minor-112bpm-Verse-High-Citadel-Triumph-inversions-Drums.mid) | Verse | Heroic Fanfare | Motif / Fanfare Call | G Natural Minor, 4/4 | 112 | Inversion: the Steel Fanfare Verse as generated, then after the Inversion button (bar 1's figure on every chord in random inversions), + Bass + Drums |
| 23 | **Herald of the Golden Bronze Gate** | 🔊 [Theme: Battle](https://github.com/Culdsteve/Bardbarian/releases/download/v3.5.0/23-E-Natural-Minor-126bpm-Verse-Battle-Herald-of-the-Golden-Bronze-Gate.mp3) · [MIDI](docs/audio/23-E-Natural-Minor-126bpm-Verse-Battle-Herald-of-the-Golden-Bronze-Gate.mid) · [Bass MIDI](docs/audio/23-E-Natural-Minor-126bpm-Verse-Battle-Herald-of-the-Golden-Bronze-Gate-Bass.mid) · [Drums MIDI](docs/audio/23-E-Natural-Minor-126bpm-Verse-Battle-Herald-of-the-Golden-Bronze-Gate-Drums.mid) | Verse | Steel & Thunder | Theme / Battle | E Natural Minor, 4/4 | 126 | Theme mode, mood Battle: a fanfare theme climbing in fourths and fifths on dotted martial rhythms over a driving ostinato, + Bass + Drums |
| 24 | **Love Theme of the Gentle Old Mill** | 🔊 [Theme: Respite](https://github.com/Culdsteve/Bardbarian/releases/download/v3.5.0/24-D-Dorian-84bpm-Verse-Respite-Love-Theme-of-the-Gentle-Old-Mill.mp3) · [MIDI](docs/audio/24-D-Dorian-84bpm-Verse-Respite-Love-Theme-of-the-Gentle-Old-Mill.mid) · [Bass MIDI](docs/audio/24-D-Dorian-84bpm-Verse-Respite-Love-Theme-of-the-Gentle-Old-Mill-Bass.mid) · [Drums MIDI](docs/audio/24-D-Dorian-84bpm-Verse-Respite-Love-Theme-of-the-Gentle-Old-Mill-Drums.mid) | Verse | Oboe & Strings | Theme / Respite | D Dorian, 4/4 | 84 | Theme mode, mood Respite: a campfire rest, slow, legato and stepwise over a warm chord, + Bass + Drums |
| 25 | **Steel of the Bright Sunlit Walls** | 🔊 [Theme: Noble](https://github.com/Culdsteve/Bardbarian/releases/download/v3.5.0/25-G-Major-Ionian-95bpm-Verse-Noble-Steel-of-the-Bright-Sunlit-Walls.mp3) · [MIDI](docs/audio/25-G-Major-Ionian-95bpm-Verse-Noble-Steel-of-the-Bright-Sunlit-Walls.mid) · [Bass MIDI](docs/audio/25-G-Major-Ionian-95bpm-Verse-Noble-Steel-of-the-Bright-Sunlit-Walls-Bass.mid) · [Drums MIDI](docs/audio/25-G-Major-Ionian-95bpm-Verse-Noble-Steel-of-the-Bright-Sunlit-Walls-Drums.mid) | Verse | Horn Section | Theme / Noble | G Major (Ionian), 4/4 | 95 | Theme mode, mood Noble: stately long notes and dotted steps arching upward over horn fifths, + Bass + Drums |
| 26 | **Chains of the Bitter Slave Pits** | 🔊 [Groove: Gallop Groove](https://github.com/Culdsteve/Bardbarian/releases/download/v3.5.0/26-A-Natural-Minor-96bpm-Verse-Chains-of-the-Bitter-Slave-Pits.mp3) · [MIDI](docs/audio/26-A-Natural-Minor-96bpm-Verse-Chains-of-the-Bitter-Slave-Pits.mid) · [Bass MIDI](docs/audio/26-A-Natural-Minor-96bpm-Verse-Chains-of-the-Bitter-Slave-Pits-Bass.mid) · [Drums MIDI](docs/audio/26-A-Natural-Minor-96bpm-Verse-Chains-of-the-Bitter-Slave-Pits-Drums.mid) | Verse | Low Strings Ostinato | Groove / Gallop Groove | A Natural Minor, 4/4 | 96 | Groove mode: the cavalry gallop riff on each chord's root with a fill into bar 4, + Bass + Drums |
| 27 | **Banners of the Golden Eagle Peak** | 🔊 [Phrase: Herald's Call](https://github.com/Culdsteve/Bardbarian/releases/download/v3.5.0/27-G-Natural-Minor-112bpm-Verse-Banners-of-the-Golden-Eagle-Peak.mp3) · [MIDI](docs/audio/27-G-Natural-Minor-112bpm-Verse-Banners-of-the-Golden-Eagle-Peak.mid) · [Bass MIDI](docs/audio/27-G-Natural-Minor-112bpm-Verse-Banners-of-the-Golden-Eagle-Peak-Bass.mid) · [Drums MIDI](docs/audio/27-G-Natural-Minor-112bpm-Verse-Banners-of-the-Golden-Eagle-Peak-Drums.mid) | Verse | Steel Trumpets | Phrase / Herald's Call | G Natural Minor, 4/4 | 112 | Phrase mode: herald lines that climb to the fifth, the last one to the octave, + Bass + Drums |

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
