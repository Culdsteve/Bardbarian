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
};

/** Defaults a Bardbarian music style ("saga") brings: musical context plus the figures and
    orchestral presets for both hands. */
struct SagaDefaults
{
    int key, scaleIndex;
    TimeSig sig;
    double bpm;
    const char* progression;
    GenMode rhMode; int rhStyle; const char* rhPreset;
    GenMode lhMode; int lhStyle; const char* lhPreset;
    float density, lhDensity;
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

    juce::StringArray arpStyles();
    juce::StringArray motifStyles();
    juce::StringArray stylesFor (GenMode m);

    /** Deterministic for a given seed: raising density adds notes rather than reshuffling. */
    Clip generate (const Clip& context, const GenParams& p);

    /** Random variation that keeps the identity of the clip (in-scale mutations). */
    Clip variation (const Clip& source, juce::Random& rng);

    int rangeOctaves (float range);

    /** Left hand that matches a right-hand clip: same key, scale, signature, bpm, progression and
        length, generated `octavesBelow` octaves lower with the left hand's own mode/style/density. */
    Clip generateLeftHand (const Clip& rightHand, const GenParams& p, int octavesBelow = 2);

    /** Remove notes at random (0..1). Seeded: a higher amount removes a superset of the notes. */
    void applyRests (Clip&, float amount, juce::int64 seed);
    /** Delete notes that start in the last `beats` of the clip so FX tails can ring out. */
    void applyLoopEnd (Clip&, double beats);
}
} // namespace arp
