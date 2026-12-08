#pragma once
#include "ParamDesc.h"
#include "OrchestraEngine.h"
#include <juce_audio_basics/juce_audio_basics.h>
#include <array>

namespace arp
{
/** Parameters of one hand's orchestral section: up to three layered Bardbarian instruments
    (e.g. horns + trombones an octave down + tuba) played by the Bardbarian hybrid orchestral
    engine, voiced by one of its hall presets, with "character" knobs that bend that voicing.
    All character knobs are centred: 0.5 = exactly as the hall preset voices the instrument. */
struct SynthParams
{
    // ensemble layers
    float inst1 = 0;                 // bard::Instrument (Horns)
    float inst2 = 0, oct2 = 0, mix2 = 0;   // 0 = none, 1..11 = instrument + 1
    float inst3 = 0, oct3 = 0, mix3 = 0;
    float oct1 = 0;
    // voicing
    float hall = 0;                  // bard::factoryPresets() index
    float brightness = 0.5f, attack = 0.5f, release = 0.5f, ensemble = 0.5f, drive = 0.5f, vibrato = 0.5f, tone = 0.5f;
    float pan = 0, width = 1;
    float marcato = 0.5f;            // velocity push: accents cross the marcato "blat" threshold sooner
    // hall reverb inside the orchestral engine
    float hallSize = 0.72f, hallMix = 0.28f;
    float level = -3;                // dB

    static const std::vector<ParamDesc<SynthParams>>& descriptors();
    static juce::StringArray instrumentNames();          // 11 instruments
    static juce::StringArray layerNames();               // "None" + 11 instruments
    static juce::StringArray hallNames();                // the Bardbarian presets
    /** "Horns + Trombones (-1) + Tuba (-1)" */
    juce::String describe() const;
};

/** One hand's orchestral section: a bard::OrchestraEngine with its notes routed to the layered
    instruments. Note events on MIDI channel 10 are the drum track and are left to the DrumKit. Call setParams() once per block; renderNextBlock() adds into the buffer. */
class HybridSynth
{
public:
    HybridSynth();
    void setParams (const SynthParams& p) { params = p; }
    const SynthParams& getParams() const { return params; }
    void prepare (double sampleRate, int blockSize);
    void renderNextBlock (juce::AudioBuffer<float>&, const juce::MidiBuffer&, int startSample, int numSamples);
    void allNotesOff (int midiChannel = 0, bool allowTailOff = false);
    void panic() { allNotesOff(); }
    int getLatencySamples() const { return engine.getLatencySamples(); }

    /** The drum the percussion layer plays for a pitch: low notes are gran cassa and toms,
        the middle is tenor drum and snares, high notes are anvils. */
    static int drumForPitch (int pitch);

private:
    SynthParams params, applied;
    bool dirty = true;
    bard::OrchestraEngine engine;
    std::vector<bard::MidiEvent> events;
    std::vector<float> l, r;
    int maxBlock = 512;
    std::array<std::array<int, 128>, 3> sounding {};   // per layer: pitch played for each input pitch (-1 none)

    void applyParams();
    void routeNote (int sampleOffset, bool on, int pitch, int velocity);
};
} // namespace arp
