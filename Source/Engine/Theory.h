#pragma once
#include <juce_core/juce_core.h>
#include <vector>

namespace arp
{
struct ScaleDef
{
    const char* name;
    std::vector<int> steps;   // semitone offsets from root, ascending, < 12
    float brightness;         // -1 (dark) .. +1 (bright), used by names/dice
};

struct ChordDef
{
    const char* name;
    const char* symbol;       // short suffix used in progression lane
    std::vector<int> intervals; // semitones from root, includes 0
};

/** num/den, or an alternating pair of bars that share a denominator (num2 > 0), e.g. 12/8 + 10/8.
    A pair counts as one "bar" for the progression and the bar grid; the inner bar line is drawn too. */
struct TimeSig
{
    int num = 4, den = 4, num2 = 0;
    bool operator== (const TimeSig& o) const { return num == o.num && den == o.den && num2 == o.num2; }
    bool operator!= (const TimeSig& o) const { return ! (*this == o); }
    bool isPair() const { return num2 > 0; }
};

namespace Theory
{
    const std::vector<ScaleDef>& scales();
    const std::vector<ChordDef>& chordTypes();     // for chord-play mode
    const std::vector<TimeSig>& timeSigs();
    juce::StringArray keyNames();                  // C, C#, ...
    juce::String noteName (int midiNote);          // e.g. "C#4"
    juce::String timeSigName (TimeSig s);
    double beatsPerBar (TimeSig s);                // in quarter notes (both bars of a pair)
    double firstBarBeats (TimeSig s);              // length of the first bar of a pair (= beatsPerBar if single)
    /** Metric groups of one (pair) bar in eighth notes, e.g. 12/8 + 10/8 -> 3 3 2 2 2 | 3 3 2 2. */
    std::vector<int> groupsInEighths (TimeSig s);

    /** Pitch of scale degree `degree` (can be negative / > size) relative to root midi note. */
    int degreeToPitch (int rootMidi, const ScaleDef& scale, int degree);
    /** Nearest scale degree for a pitch (inverse of degreeToPitch, rounding to nearest). */
    int pitchToDegree (int rootMidi, const ScaleDef& scale, int pitch);
    /** Snap pitch to nearest pitch within scale. */
    int snapToScale (int pitch, int key, const ScaleDef& scale);
    bool isInScale (int pitch, int key, const ScaleDef& scale);

    /** Parses "i VI III VII" / "I-V-vi-IV" / "1 5 6 4" into zero-based scale degrees. */
    std::vector<int> parseProgression (const juce::String& text);
    juce::String progressionToText (const std::vector<int>& degrees, const ScaleDef& scale);

    /** Triad (or 7th when `sevenths`) built on scale degree. Returns pitch offsets from key root. */
    std::vector<int> diatonicChord (const ScaleDef& scale, int degree, bool sevenths);
    /** Chord name for a degree in a key/scale, e.g. "Am" or "Fmaj7". */
    juce::String diatonicChordName (int key, const ScaleDef& scale, int degree);

    juce::StringArray progressionPresets();
}
} // namespace arp
