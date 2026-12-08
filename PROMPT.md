# Bardbarian 3.3: the update prompt

This is the prompt the **Bardbarian 3.3** update was built from. You can hand it to a developer or a coding agent as the spec. It builds on the 3.2 prompt ([docs/PROMPT-3.2.md](docs/PROMPT-3.2.md)), the 3.1 prompt ([docs/PROMPT-3.1.md](docs/PROMPT-3.1.md)) and the 3.0 prompt ([docs/PROMPT-3.0.md](docs/PROMPT-3.0.md)). The bar-select part was also applied to Arpventcha 1.5, which shares this code base. The code in this repository implements all of it.

**Downloads**

- **Windows installer (VST3 + standalone):** [Bardbarian-3.3.0-Windows-x64-Setup-unsigned.exe](https://github.com/Culdsteve/Bardbarian/releases/download/v3.3.0/Bardbarian-3.3.0-Windows-x64-Setup-unsigned.exe)
- **Windows portable zip (no installer):** [Bardbarian-3.3.0-Windows-x64-Portable.zip](https://github.com/Culdsteve/Bardbarian/releases/download/v3.3.0/Bardbarian-3.3.0-Windows-x64-Portable.zip)
- **All downloads, audio examples included (Linux too):** [Release v3.3.0](https://github.com/Culdsteve/Bardbarian/releases/tag/v3.3.0)

---

## Role

Same senior audio-software engineer (C++17, JUCE 8, VST3, MIDI, DSP). Keep every existing feature. The
audio thread stays lock-free and allocation-free. The headless render tool keeps using the same engine.

## 1. Bar select

- New **Bar** button in the toolbar (between **Clear** and the grid box). Clicking it opens a menu:
  **All bars** or **Bar 1 … Bar N** (one entry per bar of the clip, with its chord, ticked when chosen).
  The button shows the choice: `Bar: All` / `Bar 3`. **Double-clicking a bar number** in the
  sequencer's bar ruler selects that bar (double-click it again to go back to all bars). In a paired
  metre (12/8 + 10/8 …) one bar is the whole pair, as in the ruler and the progression lane.
- The sequencer shows the selected bar: the other bars are dimmed and the selected one is outlined, with
  `BAR n SELECTED` in the corner.
- **While a bar is selected, it is the only bar that changes.** Every note-changing action is confined to
  it; the other bars keep their notes exactly:
  - **Dice**: rolls the generator knobs, mode / style / section and note length (unless locked) and
    re-generates **only that bar** with a new seed. Context that belongs to the whole clip (saga, key,
    scale, metre, BPM, progression, length, instrument, chord type, speed) is not rolled while a bar is
    selected.
  - **Knobs** (density, range, rest, loop end…), **New**, **Variation**, Section / Mode / Style changes:
    re-generate only that bar.
  - **Buttons**: Quantize, Humanize, Lengths, Slide, Scatter, arrows, octave up / down, velocity and
    gate dice, Note length, Select All (selects that bar's notes) and Clear act only on that bar. Slide
    and the left / right arrows wrap inside the bar.
  - The bass and the drums of the selected bar are re-generated with it.
- Saga / key / scale / metre changes and the Bass / Drums on-off switches stay clip-wide. Hand edits
  with the mouse in the sequencer are not restricted.
- The selection resets to **All** when the bar no longer exists (shorter clip). Undo / redo as usual.

## 2. Drums

- New **Drums** toggle in the toolbar, next to **Bass** (order: FX, Bass, Drums, Quantize).
- ON: adds **battle drums and battle percussion** that match the generated MIDI, played by the
  orchestra's synthesized percussion section (gran cassa, low / low-mid / mid / high toms, tenor drum,
  snare and accented snare, suspended cymbal, tam-tam, low / high anvil):
  - **Style**: one groove per saga, built on the clip's metric groups (3+3+2+2+2 | 3+3+2+2 in 12/8 + 10/8,
    2+2+3 | 2+2+2+3 in 7/8 + 9/8 …):
    *Forge March*: a war march, gran cassa and tenor drum on the groups, snare pick-ups, anvil hammer.
    *Wheel of Toil*: a driving anvil ostinato over gran cassa.
    *Riders of Wrath*: slow doom, gran cassa, tam-tam and low toms.
    *Steel Fanfare*: heroic, snare rolls into the downbeats, cymbal crashes.
    *Tender Oath*: very soft, a sparse low tom.
    *Funeral Pyre*: a funeral toll on gran cassa and tam-tam.
    *Hyborian Battle*: taiko-style toms that follow the melody's onsets, accented snares.
  - **Section**: Intro starts sparse and crescendos; Verse plays the groove; Pre-Chorus ends on a tom
    fill; Chorus adds snare eighths and a cymbal on each bar; Bridge goes half-time; Breakdown is almost
    silent; Build-Up is a snare roll that gets denser and louder; Climax plays everything with toms on
    the melody; Ending closes on one huge gran cassa + cymbal + tam-tam hit with the final chord.
  - **Melody**: toms are added on the melody's strong onsets (accents and group starts); a sparse
    melody thins the groove. Deterministic for a seed.
- While ON, every new clip (New, Variation, knobs, Dice, sections, saga, import, Batch) gets matching
  drums (only the selected bar's when a bar is selected); OFF removes them; undoable. Drums are a
  **separate track** (`Clip::drums`), saved with sessions, presets, library and chain, drawn in the
  sequencer as a **drum strip** along the bottom (one lane per drum used) in their own colour.
- Playback: drums always play on the built-in percussion section (also when a VST3 instrument is
  hosted, which never receives them), through FX and Mixer; MIDI out on **channel 10**
  (General-MIDI-compatible keys: 36 gran cassa, 38 / 40 snares, 41–48 toms and tenor drum, 49 cymbal,
  52 tam-tam, 54 / 56 anvils). Never chorded, strummed, transposed (export key / octave included) or
  recorded. The drum engine sleeps when no drums have played for a while.
- Export: audio includes the drums; MIDI export writes a **third file** with **Drums** after the name
  (channel 10), e.g. `G Natural Minor 128bpm Chorus - Name Drums.mid`. Drag-to-DAW, chain and Batch too.
- Saved in generator templates (on / off).

## 3. Audio examples & download

- Audio examples go back, but **not into the repository** (it stays small): CI renders every demo
  with the real engine and attaches the MP3s and MIDI to the GitHub release; the README links to them.
- New demos: every saga with drums (and bass), each in a different section, and a bar-select variation.
- Self-tests: bar merge leaves other bars untouched (melody, bass, drums); transforms inside a bar wrap
  in the bar; Clear empties only the bar; drums are deterministic, use the percussion keys, follow the
  saga and section (Ending's single final hit, Build-Up's crescendo, Breakdown's near silence, Chorus
  cymbals); play once on channel 10, untransposed and unrecorded; bake, chain and clip state keep them;
  export as "… Drums.mid" on channel 10; the drum kit renders audible sound.
- README / release notes; version Bardbarian 3.3; Windows download links.
