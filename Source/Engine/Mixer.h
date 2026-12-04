#pragma once
#include <juce_dsp/juce_dsp.h>
#include <atomic>

namespace arp
{
struct FxParams;

/** One mixer preset: values for every "fx_mx*" parameter. */
struct MixerPreset
{
    juce::String name, description;
    float lowCut, monoFreq, tame, deEss, air, thresh, ratio, attack, release, makeup, compMix, drive, ceiling, limRelease, out;
};

/** Mastering-style safety chain that runs after the FX:
    rumble cut -> bass mono -> dynamic harshness tamer (2.5-4.5 kHz) -> de-esser (6-9 kHz)
    -> smooth-highs shelf -> soft-knee compressor (parallel mix) -> warmth -> trim
    -> 1.5 ms look-ahead limiter -> hard clamp at the ceiling.
    Allocation-free in process(). */
class Mixer
{
public:
    void prepare (double sampleRate);
    void reset();
    void process (float* L, float* R, int n, const FxParams&);

    float getCompReductionDb() const { return compGr.load(); }
    float getLimiterReductionDb() const { return limGr.load(); }

    static const std::vector<MixerPreset>& presets();
    static int defaultPreset() { return 0; }

private:
    struct Svf
    {
        float ic1 = 0, ic2 = 0, a1 = 0, a2 = 0, a3 = 0, k = 1;
        void set (double sr, double f, double q)
        {
            const double g = std::tan (juce::MathConstants<double>::pi * juce::jmin (f, sr * 0.45) / sr);
            k = (float) (1.0 / q);
            a1 = (float) (1.0 / (1.0 + g * (g + k)));
            a2 = (float) g * a1;
            a3 = (float) g * a2;
        }
        /** Returns the unity-gain band-pass output. */
        float band (float x)
        {
            const float v3 = x - ic2;
            const float v1 = a1 * ic1 + a2 * v3;
            const float v2 = ic2 + a2 * ic1 + a3 * v3;
            ic1 = 2.0f * v1 - ic1;
            ic2 = 2.0f * v2 - ic2;
            return v1 * k;
        }
        void clear() { ic1 = ic2 = 0; }
    };

    double sr = 44100;
    using Filter = juce::dsp::IIR::Filter<float>;
    std::array<Filter, 2> hp, air;
    float lastLowCut = -1, lastAir = 1000;
    float sideLp = 0;

    std::array<Svf, 2> harsh, sib;
    Svf harshDet, sibDet;
    float harshEnv = 0, sibEnv = 0, harshCut = 0, sibCut = 0;

    float compEnvDb = 0;

    std::vector<float> laL, laR, laReq;
    int laLen = 64, laPos = 0;
    float limGain = 1.0f;

    std::atomic<float> compGr { 0 }, limGr { 0 };
};
} // namespace arp
