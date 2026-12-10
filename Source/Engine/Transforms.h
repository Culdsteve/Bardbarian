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

    // ---- inversions
    /** Bar 1's figure replayed on every other bar's chord, each in a random inversion (0 root position,
        1 = first: chord roots up an octave, 2 = second: roots and thirds up an octave), kept in bar 1's
        register; neighbouring bars never share an inversion. Bar 1 is left alone. onlyBar >= 0: just that
        bar (bar 0: a random 1st / 2nd inversion of bar 1 itself). Returns the inversion per bar (-1 = unchanged). */
    std::vector<int> inversions (Clip&, juce::Random&, int onlyBar = -1);
    /** Bar 1's figure on bar `bar`'s chord in inversion `inv` (absolute times). */
    std::vector<Note> invertedFigure (const Clip&, int bar, int inv);
    juce::String inversionName (int inv);   // "root", "1st", "2nd"

    /** Conform a clip to another key / scale (transpose by key delta then snap into the scale). */
    void conformTo (Clip&, int key, int scaleIndex);
    /** Concatenate clips, conforming to the first clip's key, scale and bpm. */
    Clip chain (const std::vector<Clip>& clips, const std::vector<int>& repeats);
}
