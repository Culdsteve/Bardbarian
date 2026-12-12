**Bardbarian 3.5.0**: an epic barbarian arp & motif generator (VST3 + Standalone), the Arpventcha Bardbarian edition.

New in 3.5:
- **Theme, Groove and Phrase** modes in the mode dropdown (after Arpeggio and Motif). **Theme** writes a melody in a mood, chosen in the dropdown below: **Battle**, **Respite** or **Noble**. Picking a mood also sets its scale, tempo and progression unless they are locked. **Groove** plays a rhythmic riff on the chord roots: War March, Gallop Groove, Shield Stomp, Tavern Jig, Siege Engine or Forge Hammer. **Phrase** writes whole melodic sentences that end in a cadence: Herald's Call, Bard's Verse, Oath, Lament, Rallying Cry or Saga Line. The dice pick among all five modes.
- **Random Preset** button with a lock in the Instrument (VST3) tab. The button loads a random preset of the loaded VST3: one of its programs, or a `.vstpreset` file from the standard preset folders. While the lock is open, every roll of the big dice picks a random VST3 preset too.

New in 3.4:
- **Inversion** button (after Scatter): every bar plays bar 1's figure on its own chord, each in a random inversion (root, 1st, 2nd; neighbouring bars always differ). With a bar selected, only that bar.

New in 3.3:
- **Drums** button (between Bass and Quantize): battle drums and battle percussion (gran cassa, toms, tenor drum, snares, cymbal, tam-tam, anvils) that match the saga, the song section and the melody. They play on the built-in percussion (MIDI channel 10), are drawn as a drum strip in their own colour, and MIDI export writes them to a third file with **Drums** after the name.
- **Bar select** (Bar button next to Clear, or double-click a bar number in the ruler): while a bar is selected, the dice, knobs and buttons change only that bar.
- **Audio examples:** every `.mp3` below is a demo rendered by this build with the real engine.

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
| `Bardbarian-3.5.0-Windows-x64-Setup*.exe` | **Windows installer:** VST3, standalone app, demo MIDI |
| `Bardbarian-3.5.0-Windows-x64-Portable.zip` | Windows without an installer: copy `Bardbarian.vst3` to `C:\Program Files\Common Files\VST3\` |
| `Bardbarian-3.5.0-macOS-Universal*.pkg` | **macOS installer** (Apple silicon + Intel): VST3, Audio Unit, standalone app, demo MIDI |
| `Bardbarian-3.5.0-Linux-x64.tar.gz` | Linux: VST3, standalone app, demo MIDI, `install.sh` |
| `01`–`27` `*.mp3` | **Audio examples:** song sections, a chained pattern, every saga with battle drums, a bar-select variation, the Inversion button, the Battle / Respite / Noble themes, a Groove and a Phrase |
| `01`–`27` `*.mid` | The same demos as MIDI (`-Bass.mid` / `-Drums.mid`: their bass and drum tracks) |
| `SHA256SUMS.txt` | Checksums |

Files ending in **`-unsigned`** were built without code-signing certificates. If SmartScreen warns, choose *More info → Run anyway*. On a Mac, right-click the `.pkg` and choose *Open*, or use *System Settings → Privacy & Security → Open Anyway*.

Update prompt: [PROMPT.md](https://github.com/Culdsteve/Bardbarian/blob/v3.5.0/PROMPT.md).
