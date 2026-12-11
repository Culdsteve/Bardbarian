#include "ExtraModes.h"

// Bardbarian's moods (Theme), grooves and phrase styles.
namespace arp::ExtraModes
{
using V = std::vector<std::vector<double>>;

const std::vector<Feel>& moods()
{
    static const std::vector<Feel> m {
        //  name, description,
        //  light cells, busy cells,
        //  contour, step, leap, chromatic, tritone, register, vel, spread, accent, crescendo, length, swing, breath, sequence, accomp,
        //  scales, bpm, progressions
        { "Battle", "A fanfare theme that climbs in fourths and fifths on dotted, martial rhythms, hard accents and a driving eighth-note ostinato",
          V { { 1.5, 0.5, 2 }, { 1, 1, 2 }, { 0.75, 0.25, 1, 2 } }, V { { 0.75, 0.25, 0.75, 0.25, 1, 1 }, { 0.5, 0.25, 0.25, 0.5, 0.5, 2 }, { 0.75, 0.25, 0.5, 0.5, 1, 1 } },
          Rise, 0.4f, 4, 0.05f, 0.0f, 0, 0.84f, 0.1f, 0.14f, 0.15f, 0.75f, 0.0f, 0.15f, 1, Pulse8,
          { "Natural Minor", "Harmonic Minor", "Phrygian Dominant", "Dorian" }, 120, 150, { "i VI VII i", "i i VII VI", "i iv VI v" } },
        { "Respite", "A campfire rest: slow, legato and stepwise, soft, over a warm sustained chord",
          V { { 2, 2 }, { 3, 1 }, { 4 } }, V { { 1, 1, 2 }, { 1.5, 0.5, 2 }, { 2, 1, 1 } },
          Wave, 0.85f, 3, 0.0f, 0.0f, 0, 0.5f, 0.07f, 0.04f, 0.0f, 1.0f, 0.0f, 0.4f, -1, Pad,
          { "Dorian", "Celtic (Hexatonic)", "Major Pentatonic", "Mixolydian" }, 62, 86, { "i IV i VII", "i VII VI VII", "I IV I V" } },
        { "Noble", "Stately and proud: long notes and dotted steps that arch upward, horn-like open fifths beneath",
          V { { 2, 2 }, { 1.5, 0.5, 2 }, { 3, 1 } }, V { { 1, 1, 1, 1 }, { 1.5, 0.5, 1, 1 }, { 1, 0.5, 0.5, 2 } },
          Arch, 0.55f, 4, 0.03f, 0.0f, 0, 0.72f, 0.08f, 0.1f, 0.05f, 0.92f, 0.0f, 0.25f, 1, OpenFifth,
          { "Major (Ionian)", "Mixolydian", "Dorian" }, 80, 104, { "I IV V I", "I vi IV V", "I IV I V" } },
    };
    return m;
}

const std::vector<Groove>& grooves()
{
    static const std::vector<Groove> g {
        { "War March",      "Root on the beats, a march pickup into every half bar",                  "R...r.r.R...5.r.", 0.0f, 0.7f, 0, true },
        { "Gallop Groove",  "The cavalry gallop: an eighth and two sixteenths, root then fifth",      "R.rr5.55R.rr8.88", 0.0f, 0.6f, 0, true },
        { "Shield Stomp",   "Three heavy stomps and a clatter of shields",                            "R..R..R.R.R.R...", 0.0f, 0.55f, 0, true },
        { "Tavern Jig",     "A swaying jig through root, third and fifth (best in 6/8)",              "R.3.5.R.3.5.",     0.0f, 0.75f, 0, false },
        { "Siege Engine",   "Slow, crushing hits with space for the catapult to reload",              "R.......R...R.R.", 0.0f, 0.9f, -12, true },
        { "Forge Hammer",   "The forge: octave hammer blows answered by fifth sparks",                "R.8.R.8.r5r5R.8.", 0.0f, 0.5f, 0, true },
    };
    return g;
}

const std::vector<PhraseStyle>& phraseStyles()
{
    static const std::vector<PhraseStyle> p {
        { RisingLine, { "Herald's Call", "Lines that climb to the fifth like a herald's trumpet; the last one reaches the octave",
          V { { 1.5, 0.5, 2 }, { 1, 1, 2 } }, V { { 0.75, 0.25, 1, 2 }, { 0.5, 0.5, 1, 2 } },
          Rise, 0.55f, 4, 0.0f, 0.0f, 0, 0.8f, 0.08f, 0.12f, 0.12f, 0.75f, 0.0f, 0.5f, 0, OpenFifth, {}, 0, 0, {} } },
        { QuestionReply, { "Bard's Verse", "A two-bar question ending open on the fifth, answered by a reply that starts the same and comes home",
          V { { 2, 2 }, { 1.5, 0.5, 2 }, { 3, 1 } }, V { { 1, 1, 2 }, { 1, 0.5, 0.5, 2 }, { 0.5, 0.5, 1, 2 } },
          Arch, 0.75f, 3, 0.03f, 0.0f, 0, 0.68f, 0.1f, 0.08f, 0.0f, 0.9f, 0.0f, 0.6f, 0, NoAccomp, {}, 0, 0, {} } },
        { Sentence, { "Oath", "Idea, the idea a step higher, then a busier continuation sworn home to a cadence (1 + 1 + 2 bars)",
          V { { 2, 2 }, { 1, 1, 2 }, { 3, 1 } }, V { { 1, 1, 1, 1 }, { 0.5, 0.5, 1, 2 }, { 1, 0.5, 0.5, 1, 1 } },
          Arch, 0.75f, 3, 0.03f, 0.0f, 0, 0.72f, 0.1f, 0.1f, 0.05f, 0.85f, 0.0f, 0.6f, 0, NoAccomp, {}, 0, 0, {} } },
        { FallingLine, { "Lament", "Slow lines that sink from the top to the tonic, legato and quiet",
          V { { 4 }, { 2, 2 }, { 3, 1 } }, V { { 2, 1, 1 }, { 1, 1, 2 } },
          Fall, 0.85f, 2, 0.06f, 0.0f, 0, 0.56f, 0.06f, 0.04f, -0.1f, 1.0f, 0.0f, 0.5f, 0, Pad, {}, 0, 0, {} } },
        { Echo, { "Rallying Cry", "A two-bar cry, then the army's answer an octave up",
          V { { 1.5, 0.5, 2 }, { 1, 1, 2 } }, V { { 0.75, 0.25, 1, 2 }, { 0.5, 0.5, 1, 2 } },
          Arch, 0.6f, 4, 0.03f, 0.0f, 0, 0.8f, 0.08f, 0.14f, 0.0f, 0.8f, 0.0f, 0.6f, 0, NoAccomp, {}, 0, 0, {} } },
        { LongBreath, { "Saga Line", "One long four-bar phrase that rises and falls like a told tale",
          V { { 4 }, { 3, 1 }, { 2, 2 } }, V { { 2, 2 }, { 1.5, 0.5, 2 }, { 2, 1, 1 } },
          Wave, 0.85f, 3, 0.02f, 0.0f, 0, 0.62f, 0.06f, 0.05f, 0.0f, 1.0f, 0.0f, 0.9f, 0, OpenFifth, {}, 0, 0, {} } },
    };
    return p;
}
} // namespace arp::ExtraModes
