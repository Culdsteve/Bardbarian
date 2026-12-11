#pragma once
#include "Generator.h"

namespace arp
{
/** The Theme, Groove and Phrase generator modes. The engine (ExtraModes.cpp) is shared;
    each app supplies its own moods, grooves and phrase styles (ModeTables.cpp). */
namespace ExtraModes
{
    /** How the line moves in pitch. */
    enum Contour { Arch = 0, Rise, Fall, Wave, Pulse, Zigzag, Sigh };

    /** What plays under the melody (gated by density). */
    enum Accomp { NoAccomp = 0, Pad, OpenFifth, Pulse8, TritoneDrone, LowCluster, OomPah, Broken };

    /** The character of a melody: a Theme's mood, or the feel of a Phrase style. */
    struct Feel
    {
        const char* name;
        const char* description;
        std::vector<std::vector<double>> light, busy;   // one-bar rhythm cells (beats, each sums to 4)
        Contour contour;
        float step;          // probability of stepwise motion (else a leap)
        int leap;            // largest leap in scale degrees
        float chromatic;     // chromatic approach / neighbour notes
        float tritone;       // tritone leaps on weak notes
        int registerShift;   // semitones (whole octaves)
        float velocity, velSpread, accent, crescendo;
        float lengthMul;     // < 1 staccato, 1 legato
        float swing;         // 0 .. 0.33 delay of the off-beat eighths (in beats * 2)
        float breath;        // chance the phrase end is cut short for a breath
        int sequence;        // degrees the A' statement of a theme is moved (Pulse: every statement)
        Accomp accomp;
        std::vector<const char*> scales;   // scales the mood suggests (Theory::scales() names)
        int bpmLo, bpmHi;
        std::vector<const char*> progressions;
    };

    /** A groove: a one-bar riff of sixteenth steps.
        '.' rest, '-' tie, 'R' accented chord root, 'r' root, 'g' ghost root, 'b' root an octave down,
        '8' octave, '3' third, '5' fifth, '7' seventh, '2' / '4' / '6' scale steps above the root,
        '*' chord stab (triad an octave up). */
    struct Groove
    {
        const char* name;
        const char* description;
        const char* pattern;
        float swing;         // 0 .. 0.33
        float lengthMul;     // of the step length incl. ties
        int registerShift;   // semitones
        bool fills;          // a sixteenth run into every 4th bar
    };

    enum PhraseKind { QuestionReply = 0, Sentence, RisingLine, FallingLine, LongBreath, Sequence, Echo, BalladPeriod };
    struct PhraseStyle
    {
        PhraseKind kind;
        Feel feel;
    };

    // ---- per-app tables (ModeTables.cpp)
    const std::vector<Feel>& moods();
    const std::vector<Groove>& grooves();
    const std::vector<PhraseStyle>& phraseStyles();

    juce::StringArray moodNames();
    juce::StringArray grooveNames();
    juce::StringArray phraseNames();
    juce::String describe (GenMode, int style);

    /** The musical context a mood suggests: one of its scales, a tempo in its range and one of its progressions. */
    struct MoodContext { int scaleIndex; double bpm; juce::String progression; };
    MoodContext moodContext (int mood, juce::Random&);
    /** True if the chord on `degree` of the scale has a perfect fifth. */
    bool fifthAbove (const ScaleDef&, int degree);
    /** True if every chord of the progression has a perfect fifth in the scale (always for scales of < 7 notes). */
    bool progressionIsConsonant (const ScaleDef&, const juce::String& progression);

    void writeTheme (Clip&, const GenParams&);
    void writeGroove (Clip&, const GenParams&);
    void writePhrase (Clip&, const GenParams&);
}
} // namespace arp
