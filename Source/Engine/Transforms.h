#pragma once
#include "Clip.h"
#include <functional>

namespace arp::Transforms
{
    /** All transforms act on selected notes, or on every note when nothing is selected. */
    void quantize (Clip&, double grid, float strength = 1.0f);
    void humanize (Clip&, juce::Random&, float amount = 0.5f);
    void randomLengths (Clip&, juce::Random&);
    void slideRandom (Clip&, juce::Random&);        // dramatic random left/right shifts (wraps)
    void scatterPitch (Clip&, juce::Random&);       // random up/down, stays in scale
    void moveTime (Clip&, int steps);               // left / right by grid steps (wraps)
    void moveScale (Clip&, int degrees);            // up / down by scale degrees
    void selectAll (Clip&, bool select);
    void deleteSelected (Clip&);
    void duplicateSelected (Clip&);
    void transposeOctave (Clip&, int octaves);      // selected (or all) notes, +-12 semitones
    void randomizeVelocities (Clip&, juce::Random&); // musical accents, selected (or all)
    void randomizeGates (Clip&, juce::Random&);      // picks a feel then jitters, selected (or all)
    /** Transpose a whole clip to the nearest instance of `key` (-1 = keep) plus `octaves`. */
    void transposeForExport (Clip&, int key, int octaves);

    /** Note-length choices: "Free", "1/1" ... "1/32", "Legato" (index 0 = Free: lengths are left alone). */
    juce::StringArray noteLengthNames();
    double noteLengthBeats (int index);     // 0 = Free, -1 = Legato
    /** Sets every note (and the bass, if asked) to the chosen length, clamped to the clip end. */
    void setNoteLength (Clip&, int index, bool includeBass = true);

    // ---- bar select: confine changes to one bar
    /** Beat range [b0, b1) of a bar (one entry of the progression lane), clamped to the clip. */
    void barRange (const Clip&, int bar, double& b0, double& b1);
    /** `before` with the notes (and bass) of one bar replaced by those of `after` in that bar.
        Everything else (other bars, context, name) comes from `before`. Notes are cut at the bar end. */
    Clip mergeBar (const Clip& before, const Clip& after, int bar);
    /** Runs `fn` on the bar as its own little clip (starting at 0, its own chord), then puts it back:
        moves and slides wrap inside the bar, nothing leaks into the other bars. bar < 0 = whole clip. */
    void applyInBar (Clip&, int bar, const std::function<void (Clip&)>& fn);

    /** Conform a clip to another key / scale (transpose by key delta then snap into the scale). */
    void conformTo (Clip&, int key, int scaleIndex);
    /** Concatenate clips, conforming to the first clip's key, scale and bpm. */
    Clip chain (const std::vector<Clip>& clips, const std::vector<int>& repeats);
}
