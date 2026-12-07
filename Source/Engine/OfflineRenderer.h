#pragma once
#include "ArpPlayer.h"
#include "HybridSynth.h"
#include "FxChain.h"
#include "PartsSynth.h"

namespace arp
{
struct RenderOptions
{
    double sampleRate = 44100.0;
    int passes = 1;               // how many times the clip is played
    double tailSeconds = 4.0;     // reverb / release tail
    double speed = 1.0;
    bool fxEnabled = true;
    int chordType = -1;           // >= 0 renders the clip through chord-play mode with this chord
    std::vector<int> heldKeys;    // non-empty: hold these keys (keyed playback / chord shape) for the whole render
    int octave = 0;
    int strumType = 0;
    double strumMs = 0.0;
    float strumVary = 0.0f;
};

namespace OfflineRenderer
{
    /** Renders the clip through the built-in hybrid synth + FX chain. */
    juce::AudioBuffer<float> render (const Clip&, const SynthParams&, const FxParams&, const RenderOptions&);

    /** Writes .mp3 (embedded encoder) or .wav depending on the extension. */
    bool writeAudioFile (const juce::AudioBuffer<float>&, double sampleRate, const juce::File&);

    void normalise (juce::AudioBuffer<float>&, float peakDb = -1.0f);

    /** Runs the real-time player offline with these performance settings (chord mode, strum,
        octave, gate...) and captures every note it plays: "what you hear" as a clip at real tempo
        (beats are real beats, speed already applied). Transport playback, no held keys. */
    Clip bake (const Clip&, ArpPlayer::Settings, int passes = 1, double sampleRate = 48000.0);

    /** Dry render of an already-baked clip's melody + bass through the built-in synth (no performance processing). */
    juce::AudioBuffer<float> renderDry (const Clip& baked, const SynthParams&, double sampleRate, double tailSeconds);

    /** Dry render of an already-baked clip's orchestral parts (strings, woodwinds, brass, drums) through
        Bardbarian's orchestra, voiced with the synth's hall. Empty buffer when the clip has no parts. */
    juce::AudioBuffer<float> renderPartsDry (const Clip& baked, const SynthParams&, double sampleRate, double tailSeconds);

    /** The parts' orchestra voicing for a synth setting (hall preset, hall size / mix, level). */
    void voiceParts (PartsSynth&, const SynthParams&);

    /** Sums parts (with per-part gain) and runs the FX chain + mixer over the mix, block by block. */
    juce::AudioBuffer<float> mixAndMaster (const std::vector<juce::AudioBuffer<float>>& parts, const std::vector<float>& gainsDb,
                                           const FxParams&, double bpm, double sampleRate, bool fxEnabled);
}
} // namespace arp
