#pragma once
#include "Clip.h"
#include <functional>

namespace arp
{
struct GenParams
{
    GenMode mode = GenMode::Arp;
    int style = 0;
    float density = 0.6f;   // 0..1
    float range = 0.4f;     // 0..1  -> 1..4 octaves
    int lengthBars = 4;     // 1..16
    juce::int64 seed = 1;
    int section = 1;        // Generator::Section (Verse = neutral)
};

/** Defaults a Bardbarian music style ("saga") brings: musical context plus its figure and
    orchestral preset. */
struct SagaDefaults
{
    int key, scaleIndex;
    TimeSig sig;
    double bpm;
    const char* progression;
    GenMode mode; int style; const char* preset;
    float density;
};

namespace Generator
{
    /** The seven Bardbarian music styles: Forge March, Wheel of Toil, Riders of Wrath, Steel Fanfare,
        Tender Oath, Funeral Pyre, Hyborian Battle. */
    juce::StringArray sagaNames();
    juce::String sagaDescription (int saga);
    const SagaDefaults& sagaDefaults (int saga);
    /** Sets key, scale, metre, tempo and progression of `c` to the saga's (each unless locked). */
    void applySaga (Clip& c, int saga, const std::function<bool (const juce::String&)>& isLocked = {});

    /** Song sections. The generated MIDI is shaped for the section: density, register, dynamics,
        accents, harmony (the Bridge moves to the relative major side) and the way it starts / ends. */
    enum Section { SectionIntro = 0, SectionVerse, SectionPreChorus, SectionChorus, SectionBridge,
                   SectionBreakdown, SectionBuildUp, SectionClimax, SectionEnding, NumSections };
    juce::StringArray sectionNames();
    juce::String sectionDescription (int section);
    /** The progression a section plays over a base progression (Bridge: every chord a sixth up, i -> VI). */
    std::vector<int> sectionProgression (const std::vector<int>& base, int section);
    /** Inverse of sectionProgression for the harmonic shift (Ending's final i is kept). */
    std::vector<int> baseProgression (const std::vector<int>& prog, int section);

    juce::StringArray arpStyles();
    juce::StringArray motifStyles();
    /** Arp: arpeggio patterns; Motif: motif shapes; Theme: moods; Groove: riffs; Phrase: phrase forms. */
    juce::StringArray stylesFor (GenMode m);
    /** "Arpeggio", "Motif", "Theme", "Groove", "Phrase" (index = GenMode). */
    juce::StringArray modeNames();
    /** The dice's pick among the five modes. */
    GenMode randomMode (juce::Random&);
    /** "Arp", "Motif", "Theme", "Groove", "Phrase". */
    juce::String modeShortName (GenMode m);

    /** Deterministic for a given seed: raising density adds notes rather than reshuffling. */
    Clip generate (const Clip& context, const GenParams& p);

    /** Random variation that keeps the identity of the clip (in-scale mutations). */
    Clip variation (const Clip& source, juce::Random& rng);

    int rangeOctaves (float range);

    /** A bass line that matches the clip: the chord root on every bar's downbeat, plus root / fifth / octave
        on the beats where the melody has an onset. Kept under the melody. Deterministic. */
    std::vector<Note> makeBass (const Clip&);

    /** Battle drums and percussion that match the clip (pitches are bard::perc keys, played on MIDI
        channel 10): one groove per saga built on the clip's metric groups, shaped by its section
        (Intro crescendo, Pre-Chorus tom fill, Chorus snare + cymbals, Bridge half-time, Breakdown almost
        silent, Build-Up snare roll, Climax everything, Ending one final hit), with toms on the melody's
        strong onsets; a sparse melody thins the groove. Deterministic for a seed. */
    std::vector<Note> makeDrums (const Clip&, juce::int64 seed);

    /** Remove notes at random (0..1). Seeded: a higher amount removes a superset of the notes. */
    void applyRests (Clip&, float amount, juce::int64 seed);
    /** Delete notes that start in the last `beats` of the clip so FX tails can ring out. */
    void applyLoopEnd (Clip&, double beats);
}
} // namespace arp
