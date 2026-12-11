# Bardbarian 3.5: the update prompt

This is the prompt the **Bardbarian 3.5** update was built from. You can hand it to a developer or a coding agent as the spec. It builds on the 3.4 prompt ([docs/PROMPT-3.4.md](docs/PROMPT-3.4.md)) and the earlier ones in [docs](docs). The same update was applied to Arpventcha 1.7, which shares this code base; only the lists of moods, grooves and phrase styles differ. The code in this repository implements all of it.

**Downloads**

- **Windows installer (VST3 + standalone):** [Bardbarian-3.5.0-Windows-x64-Setup-unsigned.exe](https://github.com/Culdsteve/Bardbarian/releases/download/v3.5.0/Bardbarian-3.5.0-Windows-x64-Setup-unsigned.exe)
- **Windows portable zip (no installer):** [Bardbarian-3.5.0-Windows-x64-Portable.zip](https://github.com/Culdsteve/Bardbarian/releases/download/v3.5.0/Bardbarian-3.5.0-Windows-x64-Portable.zip)
- **All downloads, audio examples included (Linux too):** [Release v3.5.0](https://github.com/Culdsteve/Bardbarian/releases/tag/v3.5.0)

---

## Role

Same senior audio-software engineer (C++17, JUCE 8, VST3, MIDI, DSP). Keep every existing feature. The
audio thread stays lock-free and allocation-free. The headless render tool keeps using the same engine.

## 1. Random Preset button for the hosted VST3

- In the **Instrument (VST3)** tab, next to the instrument-template box: a **Random Preset** button
  with a **lock** right next to it.
- **Random Preset** picks a random preset of the loaded VST3 instrument:
  - if the plugin has its own programs (`getNumPrograms() > 1`), a random program that is **not** the
    current one;
  - otherwise a random `.vstpreset` for that plugin from the standard VST3 preset folders
    (`<root>/<vendor>/<plugin>/…`, sub-folders included; the plugin folder name is matched loosely and
    any vendor folder is accepted when the vendor name differs) or from the plugin bundle
    (`Contents/Resources`), never the file loaded last.
    Roots: Windows `Documents\VST3 Presets`, `%APPDATA%\VST3 Presets`, `%PROGRAMDATA%\VST3 Presets`;
    macOS `~/Library/Audio/Presets`, `/Library/Audio/Presets`; Linux `~/.vst3/presets`,
    `/usr/share/vst3/presets`, `/usr/local/share/vst3/presets`.
  - The change is made under the hosted-plugin lock (never while the audio thread is inside the
    plugin). The status line names the preset; if there is nothing to pick it says so.
  - The button is greyed out while the built-in orchestra is in use.
- **The lock** (key `vstPreset`, saved with the other locks in the session and in generator templates):
  - **unlocked** (default): every roll of the **big dice** also picks a random preset of the loaded
    VST3 (the status line adds `VST3 preset: <name>`). A dice roll with a bar selected leaves the
    instrument alone, as before.
  - **locked**: the dice keep the VST3's current preset.

## 2. Three new generator modes: Theme, Groove, Phrase

The **mode** dropdown (above the style dropdown) becomes **Arpeggio, Motif, Theme, Groove, Phrase**.
The dropdown below it lists the styles of the chosen mode; for **Theme** it lists **moods**.
All three are deterministic for a seed, respect saga / section shaping / density / range / length /
rest / loop end / note length / bass / drums / bar select / inversions / variations exactly like
Arpeggio and Motif, and stay in the clip's key and mode except where a mood asks for chromatic colour.

### Theme — a melody in a mood

- A memorable one-bar idea (two bars at 8+ bars), stated and developed as **A A′ B A″**: A′ is the
  idea moved by the mood's sequence step, B a contrasting idea (other rhythm, inverted contour, higher),
  A″ the idea again ending on a held tonic chord tone (the cadence). Two-bar clips: A A″.
- Notes on the beats land on chord tones of the bar's chord; the mood shapes everything else: rhythm
  cells (light / busy, by density), contour, steps vs. leaps, chromatic notes, register, velocity,
  accents, crescendo, articulation, swing, breaths, and an accompaniment under the melody (gated by
  density).
- **Moods:**

  | Mood | Character | Accompaniment | Scales it suggests | BPM |
  |---|---|---|---|---|
  | **Battle** | a fanfare theme climbing in fourths and fifths on dotted, martial rhythms, hard accents, crescendo | driving eighth-note ostinato | Natural Minor, Harmonic Minor, Phrygian Dominant, Dorian | 120–150 |
  | **Respite** | a campfire rest: slow, legato, stepwise, soft | sustained chord | Dorian, Celtic (Hexatonic), Major Pentatonic, Mixolydian | 62–86 |
  | **Noble** | stately long notes and dotted steps arching upward | horn-like open fifths | Major, Mixolydian, Dorian | 80–104 |

  (Arpventcha: Relaxing, Mysterious, Spooky, Suspense, Whimsical, Nostalgic, Scary, Happy, Sad.)
- **Picking a mood** in the dropdown (or the dice landing on Theme) also applies the mood's context:
  one of its scales, a tempo in its range and one of its progressions (shifted for the section, as the
  saga's are) — each **unless locked** (scale / BPM / progression locks). The status line shows the
  mood, its description, scale and BPM.
- The export / file name carries the mood after the song type: `E Natural Minor 126bpm Verse Battle - Name`.

### Groove — a rhythmic riff on the chord roots

- A one-bar riff of sixteenth steps, repeated on each bar's chord (root, third, fifth, seventh,
  octave, octave below, scale steps, chord stabs, ties, ghost notes), a sixteenth fill into every 4th
  bar, accents by position, and density thinning the weak hits only (the downbeat and accented hits
  always play). Range adds octave jumps.
- **Grooves:** War March, Gallop Groove (an eighth and two sixteenths), Shield Stomp, Tavern Jig (best
  in 6/8), Siege Engine (slow and low), Forge Hammer.

### Phrase — whole melodic sentences with cadences

- Lines with a start and an end degree, the contour as a bump on the path, ending on a held chord tone
  with a breath after it.
- **Phrase styles:** Herald's Call (lines that climb to the fifth, the last to the octave), Bard's Verse
  (a 2-bar question to the fifth and a reply that starts the same and comes home), Oath (idea, idea a
  step up, busier continuation to a cadence: 1+1+2), Lament (slow lines sinking to the tonic), Rallying
  Cry (a 2-bar cry, then the answer an octave up), Saga Line (one long 4-bar phrase).

### Everywhere else

- The **dice** pick among all five modes (Arpeggio stays the most likely, and the saga's own figure
  still comes up often), then a style / mood (each unless locked); the Batch dice do the same. Old
  sessions and templates (mode 0 / 1) load unchanged; unknown mode numbers fall back to Arpeggio.
- Style tooltips describe the selected mood / groove / phrase style.

## 3. Docs, tests & download

- Self-tests: the five modes and their style lists; the dice reach every mode; every Theme / Groove /
  Phrase style writes notes inside the clip at 1, 2, 4 and 8 bars, deterministically; every mood
  suggests one of its own scales, a tempo in its range and a valid progression; moods without chromatic
  colour stay in the scale; Battle is louder and busier than Respite; a groove repeats bar after bar
  and starts every bar on its chord's root; a phrase ends on a held chord tone; the export name carries
  the mood; the random-preset folder search finds `<vendor>/<plugin>` presets (sub-folders too, loose
  plugin-name match) and nothing else; the random program is always a different one and every other one
  is reachable.
- New audio demos: one Theme per mood, a Groove and a Phrase, with bass and battle drums (rendered by
  CI, attached to the release).
- README / release notes; version Bardbarian 3.5; Windows download links.
