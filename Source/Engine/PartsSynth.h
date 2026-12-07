#pragma once
#include "OrchestraEngine.h"
#include <juce_audio_basics/juce_audio_basics.h>
#include <array>
#include <vector>

namespace arp
{
/** Plays the orchestral parts (Strings / Woodwinds / Brass / Drums) through Bardbarian's own
    orchestra: one multitimbral bard::OrchestraEngine in performance mode, listening on the part
    channels (Orchestrator::channelFor). It reads the parts' MIDI like any synth would: CC1 / CC11
    dynamics, CC2 breath, CC74 brightness, pitch bend, legato overlaps (slurs), CC1 = 0 strings
    (pizzicato). A drum note held longer than 120 ms while CC1 is up is played as a roll: it is
    re-struck with alternating hands, louder as CC1 rises. */
class PartsSynth
{
public:
    PartsSynth();
    void prepare (double sampleRate, int blockSize);
    /** Voicing from the main synth's hall preset, hall size / mix and a level in dB. */
    void setVoicing (int hallPreset, float hallSize, float hallMix, float levelDb);
    /** Adds the parts' audio for `midi` (part channels only; channel 1 is ignored) into the buffer. */
    void renderNextBlock (juce::AudioBuffer<float>&, const juce::MidiBuffer&, int startSample, int numSamples);
    void allNotesOff();
    int getLatencySamples() const { return engine.getLatencySamples(); }

private:
    bard::OrchestraEngine engine;
    double sr = 44100.0;
    int maxBlock = 512;
    std::vector<bard::MidiEvent> events;
    std::vector<float> l, r;
    struct Voicing { int hall = -1; float size = -1, mix = -1, level = -100; } wanted, applied;

    // drum-roll interpreter
    struct Held { int inst = -1, pitch = 0; int64_t heldFor = 0, sinceHit = 0; int hand = 0; };
    std::vector<Held> held;
    std::array<float, bard::NumInstruments> cc1 {};

    void applyVoicing();
    void handle (int offset, const juce::MidiMessage&);
    void rolls (int chunkStart, int n);
};
} // namespace arp
