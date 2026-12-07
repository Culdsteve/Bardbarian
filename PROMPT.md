# Bardbarian 3.3: the update prompt

This is the prompt the **Bardbarian 3.3** update was built from. You can hand it to a developer or a coding agent as the spec. It builds on the 3.2 prompt ([docs/PROMPT-3.2.md](docs/PROMPT-3.2.md)), the 3.1 prompt ([docs/PROMPT-3.1.md](docs/PROMPT-3.1.md)) and the 3.0 prompt ([docs/PROMPT-3.0.md](docs/PROMPT-3.0.md)). The code in this repository implements all of it.

### ⬇️ Download

- **Windows installer (VST3 + standalone):** [Bardbarian-3.3.0-Windows-x64-Setup-unsigned.exe](https://github.com/Culdsteve/Bardbarian/releases/download/v3.3.0/Bardbarian-3.3.0-Windows-x64-Setup-unsigned.exe)
- **Windows portable zip (no installer):** [Bardbarian-3.3.0-Windows-x64-Portable.zip](https://github.com/Culdsteve/Bardbarian/releases/download/v3.3.0/Bardbarian-3.3.0-Windows-x64-Portable.zip)
- **All downloads (Linux too, plus the MP3 audio examples):** [Release v3.3.0](https://github.com/Culdsteve/Bardbarian/releases/tag/v3.3.0)

The installer is not code-signed. If Windows SmartScreen warns about it, choose *More info → Run anyway*.

---

## Role

Same senior audio-software engineer (C++17, JUCE 8, VST3, MIDI, DSP). Keep every existing feature. The
audio thread stays lock-free and allocation-free. The headless render tool keeps using the same engine.

## The request

> Add the following features and provide audio examples. Include a download link when finished.
>
> Add a **Strings** button, a **Woodwinds** button, a **Brass** button, and a **Drums** button that adds
> drums and/or percussion.
>
> Add **play styles**: an instrument play-style dropdown. It affects the MIDI that gets generated.

Bardbarian is a MIDI generator / processor. **It does not use keyswitches.** A play style is a
*performance*: the notes, their lengths, overlaps and timing, and the continuous controller and
pitch-bend data a player would add.

## 1. Orchestra sections (Strings, Woodwinds, Brass, Drums)

- A new **ORCHESTRA** row under the info strip. Each section has a **toggle button** (drawn in its own
  colour when on) and a **play-style dropdown** next to it. Picking a style also switches the section on.
- A section that is on adds a **part** that follows the sequence: built from the clip's melody, its chord
  progression (the chord lane) and its metre (the additive groups of 12/8+10/8, 7/8+9/8 …). It is
  rebuilt whenever the clip changes (New, Variation, dice, knobs, edits, key / scale, import, Batch …),
  and **deterministically**: the same clip and style always give the same part. Off removes it. Both are
  undoable.
- Instruments and MIDI channels (the melody and bass keep channel 1):

  | Section | Instruments | Channels |
  |---|---|---|
  | Strings | violins, low strings (celli / basses) | 2, 3 |
  | Woodwinds | flute, oboe | 4, 5 |
  | Brass | horns, trumpets, trombones, tuba | 6, 7, 8, 9 |
  | Drums | orchestral percussion on General MIDI drum keys (gran cassa 36, snare 38/40, toms 41–48, cymbal 49, tam-tam 52), timpani | 10, 11 |

- The parts are stored on the clip (`Clip::parts`, one `SectionPart` per section: notes + controller /
  pitch-bend events), saved with sessions, presets, the pattern library and chain. Generator templates
  store which sections are on and their styles.
- **Playback:** the parts play through Bardbarian's orchestra (also when a VST3 is hosted for the
  melody), through FX and Mixer, and go to **MIDI out on their own channels**, so they can drive any synth
  or sample library. Drums are never transposed; the other parts follow the held keys and the Octave knob.
- **Exports:** MP3 / WAV (and Batch) contain the parts. **MIDI export writes one extra file per section**
  next to the melody (and bass) file: `… - Name Strings.mid`, `… Woodwinds.mid`, `… Brass.mid`,
  `… Drums.mid`. Each is a Type 1 file with a track per instrument on its channel, a GM program change,
  the RPN pitch-bend range and every CC / pitch-bend event. Drag-to-DAW drags all of them; the pattern
  chain and Batch do the same.
- The piano roll shows the parts faintly in their section colours behind the notes (drums as ticks at
  the bottom). They are display-only.

## 2. Play styles: the performance data

General rules for every melodic part:

- **CC1 (dynamics / modulation) and CC11 (expression)** envelopes *per note and per phrase*: they peak
  in the middle of the note or phrase and taper down before the note-off.
- **CC2 (breath) or CC74 (brightness)** shaped in the **first 50–150 ms** of a note: the bow "bite",
  the tonguing, the burst of air.
- **14-bit pitch bend** for **vibrato** (it starts after a delay, fades in, and its rate and depth drift
  slightly so it is irregular) and for **portamento** (a short bend ramp into a slurred note). Each part
  sets the bend range with **RPN 0 = ±2 semitones** at its start.
- **Legato:** the note-off of a slurred note comes **10–30 ms after the next note-on** (measured to the
  real, humanised next onset).
- **Staccato / spiccato:** notes last **15–30 %** of the step, with velocities of **95–120**.
- **Breath and bow gaps:** **30–80 ms** silences every couple of bars (phrase edges) and after wide
  leaps; repeated notes are re-bowed / re-tongued.
- Controllers are sampled finely (every ~8 ms) and only changes are written.

Styles per section:

| Section | Play style | What it generates |
|---|---|---|
| Strings | **Arco Legato** | A voice-led violin counter-line (half-bar notes) and a low-strings root per bar. Legato overlaps, bow-change gaps at phrase edges and leaps, delayed irregular pitch-bend vibrato on held notes, portamento slides on slurs, smooth CC1 / CC11 arcs over two-bar phrases, CC74 bow bite on fresh strokes. |
| Strings | **Spiccato** | Bouncing eighths on chord tones at 15–30 % length, velocities 95–120 (accents on the downbeat and the metric groups), a CC74 bite on every stroke. |
| Strings | **Pizzicato** | Chords and bass plucks on the metric groups (plus offbeats where the melody plays): fixed **~50 ms** notes, **CC1 at zero** (no swells), and **±10 ms** micro-timing across the notes of each chord. |
| Strings | **Tremolo** | 32nd-note bowed tremolo on chord tones with an fp-crescendo on CC1 into each bar. |
| Woodwinds | **Legato Phrasing** | **Monophonic** lines: the flute on the melody (moved toward its sweet register), the oboe on an inner line. Legato overlaps, breath gaps every two bars and after leaps, fast CC2 rises and CC11 swells on sustained notes, vibrato, **velocity accents on upward leaps**. |
| Woodwinds | **Staccato** | Re-tongued eighths at 25–35 % length with CC2 tonguing spikes; the oboe answers on the offbeats. |
| Woodwinds | **Trills & Ornaments** | Trills, turns and grace notes on the long melody notes. |
| Brass | **Fanfare** | Trumpets on the tune, horns on the third and fifth, trombone stabs and pedals, tuba on the root. |
| Brass | **Legato Swells** | Chord pads with CC1 / CC11 swells and slurred voice leading; trumpets join on alternate bars. |
| Brass | **Marcato Stabs** | Short stabs at velocity 112–127 with a CC1 snap, triplet pickups in the low brass. |
| Drums | **Battle Groove** | Gran cassa, snare backbeats with ghost notes, taiko-style toms, timpani tuned to the root and fifth, a cymbal every four bars, tam-tam, timpani pickups into each phrase. |
| Drums | **Rolls: Note Repeat** | Rolls as **note-repeat streams** (timpani ~55 ms, snare ~45 ms, cymbal ~70 ms apart) with a **crescendo velocity curve**. |
| Drums | **Rolls: Held + CC1 Swell** | Rolls as **one held note with a CC1 swell** (CC1 at zero elsewhere). |

Section-wide rules:

- **Brass:** every note-on is **pushed 15–40 ms early** (trumpets least, tuba most), so the slow brass
  attack lands on the beat; high velocities with a **steep CC1 ramp** to full right after the attack.
- **Percussion:** a subtle **left / right hand velocity alternation** (±4) on every stream of hits;
  ±3 ms human timing.
- Notes pushed before the first downbeat play at the end of the previous pass when looping (and start at 0
  on the first pass and in exports).

## 3. The orchestra reads the performance

Bardbarian's own orchestra plays the parts the way a sample library would read the data (performance
mode, only for the parts, so the main instrument and the user's mod wheel behave as before):
CC1 / CC11 dynamics, CC2 breath on the winds, CC74 brightness, pitch bend with the RPN range,
**legato slurs** (an overlapping note glides without a new attack), **pizzicato** (strings whose CC1 is
at zero when the note starts are plucked: a sharp attack and a free ring past the note-off), and **held
drum rolls** (a drum note held longer than 120 ms while CC1 is up is re-struck as a roll with alternating
hands, louder as CC1 rises).

## 4. Docs, audio examples & download

- README, release notes and this prompt describe the update; version bump to **Bardbarian 3.3**.
- **Audio examples:** the render tool renders one MP3 per play style (13) plus two full-orchestra demos,
  each with its melody MIDI and section MIDI files. The MP3s are published with the release (the
  repository keeps only MIDI); `docs/audio/index.md` and the README link both.
- The engine self-tests (render tool) cover: every style builds a part, deterministically, in MIDI range;
  legato overlaps of 10–30 ms and 30–80 ms gaps; pitch-bend vibrato after RPN; CC1 arcs and CC74 bites;
  spiccato lengths and velocities; pizzicato 50 ms / CC1 0 / chord spread; monophonic winds with breaths
  and leap accents; brass pushed 15–40 ms; note-repeat crescendo and hand alternation; held roll + CC1;
  the orchestra plucking at CC1 0 and rendering the rolls; bake / pattern chain / export octave / clip
  state carrying the parts; the player putting each instrument on its own channel; the per-section MIDI
  files.
