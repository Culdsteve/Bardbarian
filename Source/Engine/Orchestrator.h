#pragma once
#include "Clip.h"

namespace arp
{
/** Bardbarian 3.3: orchestral parts that follow the sequence.

    The Strings, Woodwinds, Brass and Drums buttons each add a part built from the clip's melody,
    chord progression and metre. Every part is generated as a *performance*: the play style decides
    the notes, their lengths and overlaps, and the continuous controller / pitch-bend data a human
    player would add (no keyswitches):
      - CC1 (modulation / dynamics) and CC11 (expression) envelopes per note and per phrase
      - CC2 (breath) and CC74 (brightness) in the first 50-150 ms of a note: bow bite, tonguing, air
      - 14-bit pitch bend for delayed, slightly irregular vibrato and for portamento slides
      - legato overlaps (note-off 10-30 ms after the next note-on), staccato / spiccato lengths,
        breath and bow-change gaps (30-80 ms), brass pushed 15-40 ms early, drum rolls
    Each part plays on its own MIDI channels (see channelFor) so it can drive any synth or sample
    library, and through Bardbarian's own orchestra. */
namespace Orchestrator
{
    juce::StringArray sectionNames();                    // Strings, Woodwinds, Brass, Drums
    juce::StringArray styleNames (int section);          // the play-style dropdown items
    juce::String styleDescription (int section, int style);
    /** bard::Instrument indices a section plays (violins + low strings, flute + oboe, ...). */
    std::vector<int> instrumentsOf (int section);
    /** MIDI channel (1-based) of an orchestra instrument in the parts; the melody keeps channel 1.
        Violins 2, low strings 3, flute 4, oboe 5, horns 6, trumpets 7, trombones 8, tuba 9,
        percussion 10 (General MIDI drums), timpani 11. */
    int channelFor (int inst);
    /** The orchestra instrument of a part channel, or -1. */
    int instrumentForChannel (int channel);
    bool isDrum (int inst);
    int gmProgram (int inst);
    /** Pitch-bend range (semitones) every melodic part sets with RPN 0 at its start. */
    constexpr int kBendRange = 2;

    /** Builds a section's part for the clip, phrased in the given play style. Deterministic: the same
        clip and style always give the same part. Returns an empty part for an empty clip. */
    SectionPart makePart (const Clip&, int section, int style);

    /** Moves melodic part notes by `semitones` (drums stay); with snapKey >= 0 they are also snapped to
        that key / scale. */
    void transpose (SectionPart&, int semitones, int snapKey = -1, const ScaleDef* scale = nullptr);
    /** The part repeated `passes` times and scaled to real beats (clip beats / speed), as heard:
        notes pushed before the first downbeat start at 0 on the first pass. */
    SectionPart bake (const SectionPart&, double clipLength, int passes, double speed);
}
} // namespace arp
