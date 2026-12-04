#pragma once
#include "ParamDesc.h"
#include "Mixer.h"
#include <juce_dsp/juce_dsp.h>

namespace arp
{
struct FxParams
{
    // EQ
    float eqOn = 1, eqLowCut = 40, eqLowGain = 0, eqMidFreq = 1000, eqMidGain = 0, eqMidQ = 0.8f, eqHighGain = 0, eqHighCut = 18000;
    // Unison / ensemble
    float uniOn = 0, uniVoices = 3, uniDetune = 0.4f, uniWidth = 0.8f, uniMix = 0.4f;
    // Chorus
    float chOn = 0, chRate = 0.35f, chDepth = 0.35f, chMix = 0.3f;
    // Delay
    float dlOn = 0, dlSync = 1, dlTime = 3, dlMs = 450, dlFeedback = 0.4f, dlPingPong = 1, dlTone = 0.6f, dlMix = 0.25f;
    // Echo (tape)
    float ecOn = 0, ecSync = 1, ecTime = 4, ecMs = 380, ecFeedback = 0.45f, ecWow = 0.3f, ecTone = 0.5f, ecSpread = 0.5f, ecMix = 0.3f;
    // Reverb
    float rvOn = 1, rvSize = 0.7f, rvDamp = 0.45f, rvWidth = 1, rvPreDelay = 30, rvMix = 0.14f;
    // master
    float masterGain = 0;
    // Mixer (ear-safety mastering chain, runs even when FX are bypassed)
    float mxOn = 1, mxLowCut = 35, mxMonoFreq = 120, mxTame = 0.45f, mxDeEss = 0.35f, mxAir = -1.5f,
          mxThresh = -18, mxRatio = 2.5f, mxAttack = 20, mxRelease = 250, mxMakeup = 2, mxCompMix = 1,
          mxDrive = 0.1f, mxCeiling = -1, mxLimRelease = 120, mxOut = 0;

    static const std::vector<ParamDesc<FxParams>>& descriptors();
    static juce::StringArray delaySyncNames();
    static double delaySyncBeats (int index);
};

struct EqPreset { juce::String name; float lowCut, lowGain, midFreq, midGain, midQ, highGain, highCut; };

class FxChain
{
public:
    void prepare (double sampleRate, int blockSize);
    void reset();
    /** Process the stereo buffer in place. `bpm` drives tempo-synced delay. */
    void process (juce::AudioBuffer<float>&, const FxParams&, double bpm, bool fxEnabled);

    static const std::vector<EqPreset>& eqPresets();   // one per instrument category + utility
    static int eqPresetForCategory (const juce::String& category);
    static void applyMixerPreset (FxParams&, const MixerPreset&);
    static ParamValues mixerPresetValues (const MixerPreset&);

    const Mixer& getMixer() const { return mixer; }

private:
    double sr = 44100;
    using Filter = juce::dsp::IIR::Filter<float>;
    std::array<Filter, 2> lowCut, lowShelf, mid, highShelf, highCut;
    FxParams lastEq {};
    bool eqDirty = true;
    void updateEq (const FxParams&);

    // ensemble
    juce::AudioBuffer<float> ensBuf;
    int ensWrite = 0;
    std::array<float, 6> ensPhase {};

    juce::dsp::Chorus<float> chorus;

    juce::AudioBuffer<float> dlBuf;
    int dlWrite = 0;
    float dlLpL = 0, dlLpR = 0;
    juce::SmoothedValue<float> dlTimeSmooth;

    juce::AudioBuffer<float> ecBuf;
    int ecWrite = 0;
    float ecLpL = 0, ecLpR = 0, ecHpL = 0, ecHpR = 0, ecWowPh = 0, ecFlutPh = 0;
    juce::SmoothedValue<float> ecTimeSmooth;

    Mixer mixer;

    juce::AudioBuffer<float> preBuf;
    int preWrite = 0;
    juce::Reverb reverb;
    juce::AudioBuffer<float> wet;
};
} // namespace arp
