# Bardbarian 3.4: the update prompt

This is the prompt the **Bardbarian 3.4** update was built from. You can hand it to a developer or a coding agent as the spec. It builds on the 3.3 prompt ([docs/PROMPT-3.3.md](docs/PROMPT-3.3.md)) and the earlier ones in [docs](docs). The same update was applied to Arpventcha 1.6, which shares this code base. The code in this repository implements all of it.

**Downloads**

- **Windows installer (VST3 + standalone):** [Bardbarian-3.4.0-Windows-x64-Setup-unsigned.exe](https://github.com/Culdsteve/Bardbarian/releases/download/v3.4.0/Bardbarian-3.4.0-Windows-x64-Setup-unsigned.exe)
- **Windows portable zip (no installer):** [Bardbarian-3.4.0-Windows-x64-Portable.zip](https://github.com/Culdsteve/Bardbarian/releases/download/v3.4.0/Bardbarian-3.4.0-Windows-x64-Portable.zip)
- **All downloads, audio examples included (Linux too):** [Release v3.4.0](https://github.com/Culdsteve/Bardbarian/releases/tag/v3.4.0)

---

## Role

Same senior audio-software engineer (C++17, JUCE 8, VST3, MIDI, DSP). Keep every existing feature. The
audio thread stays lock-free and allocation-free. The headless render tool keeps using the same engine.

## 1. Inversion button

- New **Inversion** button in the toolbar, right after **Scatter**.
- **Bar 1 is the model.** Clicking it rewrites every other bar as **bar 1's figure** (same rhythm,
  lengths, velocities, gates and melodic shape) played on **that bar's chord** (from the progression
  lane), in a **randomly chosen inversion**:
  - **Root position**: the figure moved to the bar's chord, scale degree for scale degree (the nearest
    instance of the chord, so it stays in the same register).
  - **1st inversion**: as root position, but every note that is the chord's root (in bar 1: the root of
    bar 1's chord) is raised an octave, so the third becomes the lowest chord tone.
  - **2nd inversion**: the root and the third are raised an octave, so the fifth is the lowest chord tone.
  - Passing / non-chord notes follow the figure unchanged. Everything stays in the mode. After voicing,
    the bar is moved by whole octaves to the register of bar 1 (mean pitch within ±6 semitones). In a
    paired metre (12/8 + 10/8 …) one "bar" is the whole pair, as in the progression lane.
- **Random**: every click rolls new inversions. Neighbouring bars never get the same inversion, so the
  bars always differ. Bar 1 itself is left exactly as it is.
- The status line names the choice, e.g. `Inversions: bar 2 root, bar 3 1st, bar 4 2nd`.
- **Bar select**: with a bar selected, only that bar is rewritten (bar 1's figure on its chord in a
  random inversion). With **bar 1** selected, bar 1 itself gets a random 1st or 2nd inversion of its
  own chord.
- The bass and the drums follow the new notes; one undo step; works on a recorded or imported clip too
  (whatever is in bar 1). An empty bar 1 does nothing (status message).

## 2. Docs, tests & download

- Self-tests: bar 1 unchanged; every other bar has bar 1's rhythm, lengths and velocities; bar 1's
  chord tones land on chord tones of the bar's chord; root position / 1st / 2nd put the root / third /
  fifth lowest; neighbouring bars differ; different random seeds give different results; only the
  selected bar changes in bar mode; pentatonic scales stay in scale; an empty bar 1 changes nothing.
- New audio demo: a clip and its Inversion version (rendered by CI, attached to the release).
- README / release notes; version Bardbarian 3.4; Windows download links.
