#!/usr/bin/env python3
"""
Bardbarian - "Iron Oath" : an original 8-bar loopable battle cue.

Generates a Type 1 Standard MIDI File (480 PPQ, 110 BPM, 4/4, D Dorian)
with 4 named tracks:

  1. French Horns      - GM 61 French Horn  (program 60), channel 1
  2. Trumpets          - GM 57 Trumpet      (program 56), channel 2
  3. Trombones & Tuba  - GM 58 Trombone     (program 57), channel 3
                         GM 59 Tuba         (program 58), channel 4
  4. Timpani           - GM 48 Timpani      (program 47), channel 5

All themes are newly composed for this project.

Usage:  python3 generate_cue.py [output.mid]
Requires: mido (pip install mido)
"""
import sys
import mido

PPQ = 480
BEAT = PPQ
BAR = 4 * BEAT
BARS = 8
END = BARS * BAR            # 15360 ticks: loop point
TEMPO_BPM = 110

# GM programs are 1-based in the brief; MIDI program numbers are 0-based.
GM = {"horn": 61, "trumpet": 57, "trombone": 58, "tuba": 59, "timpani": 48}

# MIDI note numbers
NOTE = {}
for octv in range(0, 8):
    for name, pc in (("C", 0), ("C#", 1), ("Db", 1), ("D", 2), ("Eb", 3), ("E", 4),
                     ("F", 5), ("F#", 6), ("Gb", 6), ("G", 7), ("Ab", 8), ("A", 9),
                     ("Bb", 10), ("B", 11)):
        NOTE[f"{name}{octv}"] = 12 * (octv + 1) + pc


def n(name):
    return NOTE[name]


def t(bar, beat):
    """Tick for 1-based bar and 0-based beat position (float, in quarter notes)."""
    return int(round((bar - 1) * BAR + beat * BEAT))


class Track:
    def __init__(self, name):
        self.name = name
        self.events = []  # (tick, order, msg)

    def add(self, tick, msg, order=5):
        assert 0 <= tick <= END, (self.name, tick)
        self.events.append((tick, order, msg))

    def note(self, ch, pitch, start, length, vel):
        """start/length in ticks; note always ends at or before END."""
        end = min(start + length, END)
        assert end > start
        vel = max(1, min(127, int(round(vel))))
        self.add(start, mido.Message("note_on", channel=ch, note=pitch, velocity=vel), order=6)
        # note_off sorts before note_on at the same tick so repeated pitches retrigger cleanly
        self.add(end, mido.Message("note_off", channel=ch, note=pitch, velocity=64), order=1)

    def cc(self, ch, num, tick, value):
        value = max(0, min(127, int(round(value))))
        self.add(tick, mido.Message("control_change", channel=ch, control=num, value=value), order=3)

    def to_mido(self):
        tr = mido.MidiTrack()
        tr.append(mido.MetaMessage("track_name", name=self.name, time=0))
        evs = sorted(self.events, key=lambda e: (e[0], e[1]))
        last = 0
        for tick, _, msg in evs:
            tr.append(msg.copy(time=tick - last))
            last = tick
        tr.append(mido.MetaMessage("end_of_track", time=END - last))
        return tr


# ---------------------------------------------------------------------------
# Dynamic arc (shared by all brass CC lanes)
# forte start, rising through bars 5-6 to the ff climax, strong drive in 7-8
# ---------------------------------------------------------------------------
ARC = {1: 84, 2: 86, 3: 88, 4: 94, 5: 100, 6: 120, 7: 108, 8: 112}


def arc_at(tick):
    """Piecewise-linear arc value; bars 5-6 ramp continuously to the climax."""
    bar = tick // BAR + 1
    frac = (tick % BAR) / BAR
    if bar == 5:
        return 100 + 14 * frac
    if bar == 6:
        return 114 + 6 * min(1.0, frac * 1.5)
    return ARC[bar]


def cc_lanes(track, ch, sustained, start_values=(84, 90, 100)):
    """
    Writes CC7 (volume), CC1 (mod/dynamics), CC11 (expression).
    - tick 0: reset CC7/CC1/CC11 to the starting values so every loop pass is identical
    - each sustained note (>= 1 beat) gets a swell from ~50 up toward the arc ceiling
    - between swells the lanes follow the dynamic arc
    sustained: list of (start_tick, end_tick)
    """
    cc1_0, cc11_0, cc7 = start_values
    track.cc(ch, 7, 0, cc7)
    track.cc(ch, 1, 0, cc1_0)
    track.cc(ch, 11, 0, cc11_0)

    step = BEAT // 8  # 60-tick resolution for curves
    sustained = sorted(sustained)
    for (s, e) in sustained:
        if s == 0:
            continue  # tick 0 already holds the reset values; first swell starts after it
    # Build a target curve per tick on the grid
    def target(tick, lane):
        base = arc_at(tick)
        for (s, e) in sustained:
            if s <= tick < e:
                pos = (tick - s) / max(1, (e - s))
                # swell: start low (mp ~50-ish scaled by arc), rise to near the arc ceiling
                lo = 50 + (base - 84) * 0.5
                hi = min(120, base + 8)
                shape = pos ** 0.8
                v = lo + (hi - lo) * shape
                return v if lane == 1 else 0.55 * v + 0.45 * min(127, base + 4)
        return base if lane == 1 else min(127, base + 4)

    for lane in (1, 11):
        prev = cc1_0 if lane == 1 else cc11_0
        tick = step
        while tick < END:
            v = int(round(target(tick, lane)))
            if v != prev:
                track.cc(ch, lane, tick, v)
                prev = v
            tick += step


# ---------------------------------------------------------------------------
# 1. FRENCH HORNS  (ch 1 -> index 0)  range F3..D5, vel 70..115
# Phrase 1 (bars 1-4) = question, ends open on G over C.
# Phrase 2 (bars 5-8) = answer, climax D5 in bar 6, ends on open A (5th of A5).
# Gaps at bar 2 beat 4, bar 4 beat 4, bar 6 beat 4 and bar 8 beats 3-4 leave room
# for the trumpet calls.
# (bar, beat, length_in_beats, note, velocity)
# ---------------------------------------------------------------------------
TRIP_Q = 2.0 / 3.0   # quarter-note triplet
TRIP_8 = 1.0 / 3.0   # eighth-note triplet

HORN = [
    # bar 1  Dm  - open 5th leap D->A, held and swelling
    (1, 0.0, 1.0, "D4", 100),
    (1, 1.0, 3.0, "A4", 78),
    # bar 2  C   - quarter-note triplet turn, settles on E, rest on beat 4
    (2, 0.0, TRIP_Q, "G4", 96),
    (2, TRIP_Q, TRIP_Q, "A4", 90),
    (2, 2 * TRIP_Q, TRIP_Q, "G4", 88),
    (2, 2.0, 1.0, "E4", 84),
    # bar 3  Bb  - darker colour (Bb), 4th F->Bb
    (3, 0.0, 1.5, "F4", 92),
    (3, 1.5, 0.5, "D4", 86),
    (3, 2.0, 1.0, "F4", 90),
    (3, 3.0, 1.0, "Bb4", 96),
    # bar 4  C   - rises to C5, falls a 4th to G: the unanswered question
    (4, 0.0, 2.0, "C5", 80),
    (4, 2.0, 1.0, "G4", 92),
    # bar 5  Dm  - the answer begins: D->A again, then G-A push
    (5, 0.0, 1.0, "D4", 104),
    (5, 1.0, 2.0, "A4", 82),
    (5, 3.0, 0.5, "G4", 98),
    (5, 3.5, 0.5, "A4", 102),
    # bar 6  G (Dorian IV) - climax: D5 held ff over G (B natural colour), rest beat 4
    (6, 0.0, 3.0, "D5", 115),
    # bar 7  Bb -> C - descending answer through F/Bb then C/G
    (7, 0.0, TRIP_Q, "Bb4", 108),      # quarter-note triplet in open 4ths over Bb
    (7, TRIP_Q, TRIP_Q, "F4", 100),
    (7, 2 * TRIP_Q, TRIP_Q, "Bb4", 104),
    (7, 2.0, 1.0, "C5", 106),
    (7, 3.0, 1.0, "G4", 100),
    # bar 8  A5  - open 5th E->A, left hanging (no C#), rest beats 3-4
    (8, 0.0, 1.0, "E4", 104),
    (8, 1.0, 1.0, "A4", 112),
]

# ---------------------------------------------------------------------------
# 2. TRUMPETS (ch 2 -> index 1) range A4..A5, vel 90..127, staccato ~50%
# Plays only in the horn gaps (plus marcato downbeat stabs on bars 1 and 5,
# where the horns are re-attacking rather than sustaining).
# ---------------------------------------------------------------------------
TPT = []


def tpt_triplet(bar, beat, notes, vels):
    for i, (nn, v) in enumerate(zip(notes, vels)):
        TPT.append((bar, beat + i * TRIP_8, TRIP_8 * 0.5, nn, v))


# bar 1 downbeat stab (open 5th D5+A5), marcato length 65% of an eighth
for nn in ("D5", "A5"):
    TPT.append((1, 0.0, 0.5 * 0.65, nn, 122))
# bar 2 beat 4: D-A-D call
tpt_triplet(2, 3.0, ["D5", "A4", "D5"], [104, 96, 112])
# bar 3 beat 2 off-beat answer while horns move (horn D4 eighth): short D-A
TPT.append((3, 1.5, 0.25, "A4", 94))
# bar 4 beat 4: rising A-D-A call, crescendo into bar 5
tpt_triplet(4, 3.0, ["A4", "D5", "A5"], [102, 114, 124])
# bar 5 downbeat stab
for nn in ("D5", "A5"):
    TPT.append((5, 0.0, 0.5 * 0.65, nn, 125))
# bar 6 beat 4 (after the horn climax): marcato A-D-A blaze
tpt_triplet(6, 3.0, ["A5", "D5", "A5"], [124, 118, 127])
# bar 8 beats 3-4: A-E-A then hammered A5 triplet driving back to bar 1
tpt_triplet(8, 2.0, ["A4", "E5", "A5"], [108, 116, 122])
tpt_triplet(8, 3.0, ["A5", "A5", "A5"], [120, 124, 127])

# ---------------------------------------------------------------------------
# 3. LOW BRASS: trombones (ch 3 -> index 2) open 4ths/5ths D1..D3,
#               tuba (ch 4 -> index 3) root an octave below the trombone root.
# Per bar: marcato stab on beat 1 (60-70% of a quarter), then a sustained pedal.
# Triplet pickups (beat 4 of bars 4 and 7) into bars 5 and 8.
# ---------------------------------------------------------------------------
# trombone voicing: (root, fifth below root) -> open 4th, all <= D3
TBN_CHORD = {
    "D": ("D3", "A2"),
    "C": ("C3", "G2"),
    "Bb": ("Bb2", "F2"),
    "G": ("G2", "D2"),
    "A": ("A2", "E2"),
}
TUBA_ROOT = {"D": "D2", "C": "C2", "Bb": "Bb1", "G": "G1", "A": "A1"}

# (bar, beat, chord, stab_vel, pedal_end_beat)
LOW_PLAN = [
    (1, 0.0, "D", 124, 4.0),
    (2, 0.0, "C", 118, 4.0),
    (3, 0.0, "Bb", 120, 4.0),
    (4, 0.0, "C", 120, 3.0),   # pickup on beat 4
    (5, 0.0, "D", 126, 4.0),
    (6, 0.0, "G", 127, 4.0),
    (7, 0.0, "Bb", 122, 2.0),
    (7, 2.0, "C", 118, 3.0),   # pickup on beat 4
    (8, 0.0, "A", 127, 4.0),
]
PICKUPS = {
    4: (["A2", "B2", "C3"], ["A1", "B1", "C2"], [112, 118, 125]),   # rising into D (bar 5)
    7: (["D3", "C3", "B2"], ["D2", "C2", "B1"], [114, 120, 126]),   # falling into A (bar 8)
}

# ---------------------------------------------------------------------------
# 4. TIMPANI (ch 5 -> index 4)  D2 / A2 only
# ---------------------------------------------------------------------------
D2, A2 = n("D2"), n("A2")


def build():
    horns = Track("French Horns")
    tpts = Track("Trumpets")
    low = Track("Trombones & Tuba")
    timp = Track("Timpani")

    # Conductor info lives in the first track of this Type 1 file.
    horns.add(0, mido.MetaMessage("set_tempo", tempo=mido.bpm2tempo(TEMPO_BPM)), order=0)
    horns.add(0, mido.MetaMessage("time_signature", numerator=4, denominator=4,
                                  clocks_per_click=24, notated_32nd_notes_per_beat=8), order=0)
    horns.add(0, mido.MetaMessage("key_signature", key="Dm"), order=0)  # D minor sig; B naturals as accidentals
    horns.add(0, mido.MetaMessage("marker", text="Loop Start"), order=0)

    # ---------------- Horns ----------------
    ch = 0
    horns.add(0, mido.Message("program_change", channel=ch, program=GM["horn"] - 1), order=2)
    sustained = []
    for bar, beat, length, nn, vel in HORN:
        s = t(bar, beat)
        ln = int(round(length * BEAT))
        # legato for long notes (95%), slightly detached for short ones (88%)
        dur = int(ln * (0.95 if length >= 1.0 else 0.88))
        horns.note(ch, n(nn), s, dur, vel)
        if length >= 1.0:
            sustained.append((s, s + dur))
    cc_lanes(horns, ch, sustained, start_values=(84, 92, 100))

    # ---------------- Trumpets ----------------
    ch = 1
    tpts.add(0, mido.Message("program_change", channel=ch, program=GM["trumpet"] - 1), order=2)
    for bar, beat, length, nn, vel in TPT:
        tpts.note(ch, n(nn), t(bar, beat), max(20, int(round(length * BEAT))), vel)
    # trumpets have no long notes; lanes follow the arc with gentle swells on each call
    calls = [(t(2, 3.0), t(3, 0.0)), (t(4, 3.0), t(5, 0.0)), (t(6, 3.0), t(7, 0.0)),
             (t(8, 2.0), END)]
    cc_lanes(tpts, ch, calls, start_values=(90, 96, 100))

    # ---------------- Low brass ----------------
    tbn, tuba = 2, 3
    low.add(0, mido.Message("program_change", channel=tbn, program=GM["trombone"] - 1), order=2)
    low.add(0, mido.Message("program_change", channel=tuba, program=GM["tuba"] - 1), order=2)
    tbn_sus, tuba_sus = [], []
    for bar, beat, chord, stab_v, pedal_end in LOW_PLAN:
        s = t(bar, beat)
        stab_len = int(BEAT * 0.65)                 # marcato: 65% of a quarter
        root, fifth = TBN_CHORD[chord]
        for nn in (root, fifth):
            low.note(tbn, n(nn), s, stab_len, stab_v)
        low.note(tuba, n(TUBA_ROOT[chord]), s, stab_len, stab_v - 2)
        # sustained pedal re-enters right after the stab (fp-crescendo effect)
        ps = s + int(BEAT * 0.75)
        pe = t(bar, pedal_end) - 12
        if pe - ps >= BEAT // 2:
            low.note(tbn, n(root), ps, pe - ps, 82)
            low.note(tbn, n(fifth), ps, pe - ps, 78)
            low.note(tuba, n(TUBA_ROOT[chord]), ps, pe - ps, 86)
            tbn_sus.append((ps, pe))
            tuba_sus.append((ps, pe))
    for bar, (tb_notes, tu_notes, vels) in PICKUPS.items():
        for i in range(3):
            s = t(bar, 3.0 + i * TRIP_8)
            ln = int(BEAT * TRIP_8 * 0.68)
            low.note(tbn, n(tb_notes[i]), s, ln, vels[i])
            low.note(tuba, n(tu_notes[i]), s, ln, vels[i] - 2)
    cc_lanes(low, tbn, tbn_sus, start_values=(84, 92, 100))
    cc_lanes(low, tuba, tuba_sus, start_values=(84, 92, 100))

    # ---------------- Timpani ----------------
    ch = 4
    timp.add(0, mido.Message("program_change", channel=ch, program=GM["timpani"] - 1), order=2)
    timp.cc(ch, 7, 0, 100)
    timp.cc(ch, 11, 0, 127)
    timp.cc(ch, 1, 0, 64)

    def hit(bar, beat, pitch, vel, length=0.45):
        timp.note(ch, pitch, t(bar, beat), int(BEAT * length), vel)

    def trip8(bar, beat, pitches, vels):
        for i, (p, v) in enumerate(zip(pitches, vels)):
            hit(bar, beat + i * TRIP_8, p, v, TRIP_8 * 0.9)

    def roll(bar, start_beat, pitch, v0=60, v1=120):
        """32nd-note roll from start_beat to the end of the bar, velocity ramp v0->v1."""
        step = 0.125
        count = int(round((4.0 - start_beat) / step))
        for i in range(count):
            v = v0 + (v1 - v0) * (i / max(1, count - 1)) ** 1.3
            hit(bar, start_beat + i * step, pitch, v, step * 0.9)

    # bar 1: thunderous downbeat, D-A quarter pulse
    hit(1, 0, D2, 124); hit(1, 1, A2, 96); hit(1, 2, D2, 108); hit(1, 3, A2, 98)
    # bar 2: pulse with a triplet burst on beat 4 (under the trumpet call)
    hit(2, 0, D2, 120); hit(2, 1, A2, 94); hit(2, 2, D2, 104)
    trip8(2, 3, [A2, A2, D2], [96, 102, 110])
    # bar 3: syncopated, quarter-triplet A-D-A across beats 3-4
    hit(3, 0, D2, 121); hit(3, 1, A2, 96); hit(3, 1.5, A2, 88)
    for i, (p, v) in enumerate(zip([A2, D2, A2], [104, 100, 110])):
        hit(3, 2 + i * TRIP_Q, p, v, 0.6)
    # bar 4: pulse then 32nd roll on A over beats 3-4, crescendo 60->120 into bar 5
    hit(4, 0, D2, 120); hit(4, 1, A2, 98)
    roll(4, 2.0, A2)
    # bar 5: answer phrase, driving
    hit(5, 0, D2, 126); hit(5, 1, A2, 100)
    trip8(5, 2, [D2, A2, D2], [104, 98, 110]); hit(5, 3, A2, 104)
    # bar 6: climax - downbeat ff, triplet bursts on beats 2 and 4
    hit(6, 0, D2, 127)
    trip8(6, 1, [A2, A2, D2], [100, 106, 112])
    hit(6, 2, D2, 116)
    trip8(6, 3, [A2, D2, A2], [110, 116, 124])
    # bar 7: pulse
    hit(7, 0, D2, 124); hit(7, 1, A2, 100); hit(7, 2, D2, 118); hit(7, 2.5, D2, 96)
    trip8(7, 3, [A2, A2, A2], [104, 110, 118])
    # bar 8: A downbeat, then 32nd roll on A from beat 3, landing on bar 1's D downbeat
    hit(8, 0, A2, 124); hit(8, 1, D2, 104)
    roll(8, 2.0, A2)

    mid = mido.MidiFile(type=1, ticks_per_beat=PPQ)
    for tr in (horns, tpts, low, timp):
        mid.tracks.append(tr.to_mido())
    return mid


def verify(mid):
    """Loop-safety checks."""
    assert mid.type == 1 and mid.ticks_per_beat == 480 and len(mid.tracks) == 4
    first_note = END
    for tr in mid.tracks:
        tick, on = 0, {}
        for msg in tr:
            tick += msg.time
            if msg.type == "note_on" and msg.velocity > 0:
                key = (msg.channel, msg.note)
                assert key not in on, f"overlapping note {key} at {tick} in {tr.name}"
                on[key] = tick
                first_note = min(first_note, tick)
            elif msg.type in ("note_off",) or (msg.type == "note_on" and msg.velocity == 0):
                on.pop((msg.channel, msg.note), None)
            if msg.type == "set_tempo":
                assert tick == 0
        assert not on, f"hanging notes in {tr.name}: {on}"
        assert tick == END, f"{tr.name} ends at {tick}, expected {END}"
    assert first_note == 0
    return True


if __name__ == "__main__":
    out = sys.argv[1] if len(sys.argv) > 1 else "Bardbarian_IronOath_Dm_110bpm.mid"
    mid = build()
    verify(mid)
    mid.save(out)
    print(f"wrote {out}: {len(mid.tracks)} tracks, {END} ticks ({BARS} bars), "
          f"{mid.length:.4f} s")
