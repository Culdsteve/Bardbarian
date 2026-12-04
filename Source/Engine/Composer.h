// Bardbarian - generative composer.
// Builds a multitrack, loopable orchestral cue (30 s - 2 min) from a style, a key and a seed.
// The same settings always produce the same score.
#pragma once

#include "Score.h"

#include <cstdint>
#include <string>

namespace bard
{

enum Style : int
{
    StyleForge = 0,   // mixed-metre war march: 12/8 (3+3+2+2+2) + 10/8 (3+3+2+2), ~128 BPM
    StyleWheel,       // grinding ostinato with a gradual accelerando
    StyleDoom,        // barked Latin choir chant, Dies Irae, tritones
    StyleFanfare,     // heroic brass fanfare in the relative major, open fifths
    StyleTender,      // rubato love-theme adagio, solo oboe and strings
    StylePyre,        // funeral elegy, legato choir, brass chorale, tam-tam
    StyleBattle,      // asymmetric action: 7/8 + 9/8, string ostinati, drums
    NumStyles
};

enum Mode : int
{
    ModeAuto = 0,
    ModeAeolian,
    ModeDorian,
    ModePhrygian,
    ModeHarmonicMinor,
    NumModes
};

const char* styleName (int style);
const char* styleDescription (int style);
const char* modeName (int mode);
const char* keyName (int pitchClass);   // "C", "C#", "D", "Eb", ...

struct GenSettings
{
    int style = StyleForge;
    int key = -1;                 // pitch class 0..11 of the minor tonic; -1 = style default
    int mode = ModeAuto;
    double tempo = 0.0;           // quarter-note BPM; 0 = style default
    double lengthSeconds = 60.0;  // target loop length, 30..120 (the result is whole phrases)
    uint32_t seed = 1;
    float intensity = 0.75f;      // 0..1: dynamics, density of percussion and doublings
    bool choir = true;
    bool percussion = true;
    int accelerando = -1;         // -1 style default (on for Wheel), 0 off, 1 on
};

struct GenResult
{
    Score score;
    std::string summary;          // e.g. "Forge March | G Aeolian | 12/8 + 10/8 | 128 BPM | 24 bars | 1:02.4"
    int keyUsed = 7;
    int modeUsed = ModeAeolian;
    double tempoUsed = 128.0;
};

GenResult compose (const GenSettings& settings);

/** One part of a composed cue, for the arp & motif generator. Ticks are kPPQ per quarter note. */
struct PhrasePart
{
    std::vector<NoteEvent> notes;
    int lengthTicks = 0;
    std::vector<MeterEvent> meters;   // the style's metre cycle over the part
};

/** Leitmotif A (which = 0) or B (which = 1) of the cue as one 4-bar phrase in the style's metre
    cycle, the way the lead instrument states it; pitches around `tonicMidi`. */
PhrasePart leitmotif (const GenSettings& settings, int which, int tonicMidi);

/** What `instrument` plays in the composed cue, starting at the first bar of the main (A) section,
    for `ticks` ticks (the cue loops if it is shorter). */
PhrasePart scorePart (const GenSettings& settings, int instrument, int ticks);

/** File-name friendly description, e.g. "Bardbarian_Forge_Gm_128bpm_s1234". */
std::string suggestedFileName (const GenSettings& settings, const GenResult& result);

} // namespace bard
