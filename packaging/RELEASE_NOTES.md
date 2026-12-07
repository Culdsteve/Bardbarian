**Bardbarian 3.3.0**: an epic barbarian arp & motif generator (VST3 + Standalone), the Arpventcha Bardbarian edition.

New in 3.3:
- **Strings, Woodwinds, Brass and Drums buttons:** orchestral parts that follow the sequence (melody, chords, metre). Drums covers orchestral percussion and timpani.
- **Play-style dropdown per section**, shaping the MIDI that is generated, with no keyswitches:
  - Strings: Arco Legato, Spiccato, Pizzicato, Tremolo
  - Woodwinds: Legato Phrasing, Staccato, Trills & Ornaments
  - Brass: Fanfare, Legato Swells, Marcato Stabs
  - Drums: Battle Groove, Rolls: Note Repeat, Rolls: Held + CC1 Swell

  The performance data includes CC1 / CC11 arcs, CC2 / CC74 attacks, 14-bit pitch-bend vibrato and slides, legato overlaps of 10–30 ms, 30–80 ms breaths, brass pushed 15–40 ms early, and drum rolls with hand alternation.
- Each section plays on its **own MIDI channels** (2–11) and through the built-in orchestra, and **MIDI export writes one file per section** (`… Strings.mid`, `… Woodwinds.mid`, `… Brass.mid`, `… Drums.mid`).
- **Audio examples:** `14`–`28` `*.mp3`, one per play style plus two full-orchestra demos.

New in 3.2:
- **Bass** button (between FX and Quantize): a matching bass line drawn in its own colour; MIDI export writes it to a second file with **Bass** after the name.
- **Song type in file names:** `Key Scale BPM Section - Name`.
- **Generator templates:** save / load every setting, including the locks.
- **Note length** dropdown with a lock, next to the chord progression.

New in 3.1:
- **Song sections:** a lockable Section box (Intro, Verse, Pre-Chorus, Chorus, Bridge, Breakdown, Build-Up, Climax, Ending). The generated MIDI matches the section.
- **Pattern chain:** "+ Add Sequencer To Chain", Play / Stop, and DRAG MIDI / MIDI / MP3 / WAV export of the whole chain.
- **One part:** the left hand / right hand split is removed, so there is one sequencer and one instrument again.
- **Toolbar:** pointer-arrow Select, dotted-square Select All and cancel-symbol None sit together. The keyboard and clock icons are gone.

### Downloads
| File | What it is |
|---|---|
| `Bardbarian-3.3.0-Windows-x64-Setup*.exe` | **Windows installer:** VST3, standalone app, demo MIDI |
| `Bardbarian-3.3.0-Windows-x64-Portable.zip` | Windows without an installer: copy `Bardbarian.vst3` to `C:\Program Files\Common Files\VST3\` |
| `Bardbarian-3.3.0-Linux-x64.tar.gz` | Linux: VST3, standalone app, demo MIDI, `install.sh` |
| `01`–`13` `*.mp3` / `*.mid` | Demo song sections and a chained pattern (audio + MIDI) |
| `14`–`28` `*Orchestra*.mp3` / `*.mid` | 3.3 orchestra demos: one per play style, two full-orchestra (audio, melody MIDI, section MIDI) |
| `SHA256SUMS.txt` | Checksums |

Files ending in **`-unsigned`** were built without code-signing certificates. If SmartScreen warns, choose *More info → Run anyway*.

Update prompt: [PROMPT.md](https://github.com/Culdsteve/Bardbarian/blob/v3.3.0/PROMPT.md).
