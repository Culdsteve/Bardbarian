#pragma once
#include "OrchestraEngine.h"
#include <juce_audio_basics/juce_audio_basics.h>
#include <vector>

namespace arp
{
/** The battle-drum section: a bard::OrchestraEngine that only plays its synthesized percussion
    (gran cassa, toms, tenor drum, snares, cymbal, tam-tam, anvils) in the Bronze Age Hall voicing.
    It plays the MIDI channel 10 note events of a buffer (General-MIDI style drum keys, bard::perc)
    and ignores everything else, so the drums sound the same whatever instrument plays the melody. */
class DrumKit
{
public:
    static constexpr int channel = 10;

    DrumKit();
    void prepare (double sampleRate, int blockSize);
    /** Adds the drums for `numSamples` samples of `midi` (channel 10 only) into `out` at `startSample`. */
    void render (juce::AudioBuffer<float>& out, const juce::MidiBuffer& midi, int startSample, int numSamples);
    void allNotesOff();

private:
    bard::OrchestraEngine engine;
    std::vector<bard::MidiEvent> events;
    std::vector<float> l, r;
    int maxBlock = 512;
    double sr = 44100.0;
    int idleSamples = 1 << 30;   // since the last drum event: the engine sleeps once its tails are gone
};
} // namespace arp
