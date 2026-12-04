#include "FxChain.h"

namespace arp
{
using P = ParamDesc<FxParams>;

juce::StringArray FxParams::delaySyncNames() { return { "1/32", "1/16", "1/8", "1/8 dot", "1/4", "1/4 dot", "1/2", "1/8 trip", "1/4 trip", "1 bar" }; }

double FxParams::delaySyncBeats (int i)
{
    static const double b[] = { 0.125, 0.25, 0.5, 0.75, 1.0, 1.5, 2.0, 1.0 / 3.0, 2.0 / 3.0, 4.0 };
    return b[juce::jlimit (0, 9, i)];
}

const std::vector<P>& FxParams::descriptors()
{
    static const std::vector<P> d {
        { "fx_eqOn",      "EQ On",        0, 1, 1, 0, {}, true, &FxParams::eqOn },
        { "fx_eqLowCut",  "Low Cut",      20, 1000, 40, 150, {}, false, &FxParams::eqLowCut, " Hz" },
        { "fx_eqLowGain", "Low Shelf",   -18, 18, 0, 0, {}, false, &FxParams::eqLowGain, " dB" },
        { "fx_eqMidFreq", "Mid Freq",     150, 8000, 1000, 1000, {}, false, &FxParams::eqMidFreq, " Hz" },
        { "fx_eqMidGain", "Mid Gain",    -18, 18, 0, 0, {}, false, &FxParams::eqMidGain, " dB" },
        { "fx_eqMidQ",    "Mid Q",        0.2f, 6, 0.8f, 1.0f, {}, false, &FxParams::eqMidQ },
        { "fx_eqHighGain","High Shelf",  -18, 18, 0, 0, {}, false, &FxParams::eqHighGain, " dB" },
        { "fx_eqHighCut", "High Cut",     1000, 20000, 18000, 5000, {}, false, &FxParams::eqHighCut, " Hz" },
        { "fx_uniOn",     "Unison On",    0, 1, 0, 0, {}, true, &FxParams::uniOn },
        { "fx_uniVoices", "Unison Voices",2, 6, 3, 0, {}, false, &FxParams::uniVoices },
        { "fx_uniDetune", "Unison Detune",0, 1, 0.4f, 0, {}, false, &FxParams::uniDetune },
        { "fx_uniWidth",  "Unison Width", 0, 1, 0.8f, 0, {}, false, &FxParams::uniWidth },
        { "fx_uniMix",    "Unison Mix",   0, 1, 0.4f, 0, {}, false, &FxParams::uniMix },
        { "fx_chOn",      "Chorus On",    0, 1, 0, 0, {}, true, &FxParams::chOn },
        { "fx_chRate",    "Chorus Rate",  0.05f, 5, 0.35f, 0.8f, {}, false, &FxParams::chRate, " Hz" },
        { "fx_chDepth",   "Chorus Depth", 0, 1, 0.35f, 0, {}, false, &FxParams::chDepth },
        { "fx_chMix",     "Chorus Mix",   0, 1, 0.3f, 0, {}, false, &FxParams::chMix },
        { "fx_dlOn",      "Delay On",     0, 1, 0, 0, {}, true, &FxParams::dlOn },
        { "fx_dlSync",    "Delay Sync",   0, 1, 1, 0, {}, true, &FxParams::dlSync },
        { "fx_dlTime",    "Delay Note",   0, 9, 3, 0, FxParams::delaySyncNames(), false, &FxParams::dlTime },
        { "fx_dlMs",      "Delay Time",   10, 2000, 450, 400, {}, false, &FxParams::dlMs, " ms" },
        { "fx_dlFeedback","Feedback",     0, 0.95f, 0.4f, 0, {}, false, &FxParams::dlFeedback },
        { "fx_dlPingPong","Ping-Pong",    0, 1, 1, 0, {}, true, &FxParams::dlPingPong },
        { "fx_dlTone",    "Delay Tone",   0, 1, 0.6f, 0, {}, false, &FxParams::dlTone },
        { "fx_dlMix",     "Delay Mix",    0, 1, 0.25f, 0, {}, false, &FxParams::dlMix },
        { "fx_ecOn",      "Echo On",      0, 1, 0, 0, {}, true, &FxParams::ecOn },
        { "fx_ecSync",    "Echo Sync",    0, 1, 1, 0, {}, true, &FxParams::ecSync },
        { "fx_ecTime",    "Echo Note",    0, 9, 4, 0, FxParams::delaySyncNames(), false, &FxParams::ecTime },
        { "fx_ecMs",      "Echo Time",    20, 2000, 380, 400, {}, false, &FxParams::ecMs, " ms" },
        { "fx_ecFeedback","Echo Feedback",0, 1.1f, 0.45f, 0, {}, false, &FxParams::ecFeedback },
        { "fx_ecWow",     "Echo Wow",     0, 1, 0.3f, 0, {}, false, &FxParams::ecWow },
        { "fx_ecTone",    "Echo Tone",    0, 1, 0.5f, 0, {}, false, &FxParams::ecTone },
        { "fx_ecSpread",  "Echo Spread",  0, 1, 0.5f, 0, {}, false, &FxParams::ecSpread },
        { "fx_ecMix",     "Echo Mix",     0, 1, 0.3f, 0, {}, false, &FxParams::ecMix },
        { "fx_rvOn",      "Reverb On",    0, 1, 1, 0, {}, true, &FxParams::rvOn },
        { "fx_rvSize",    "Reverb Size",  0, 1, 0.7f, 0, {}, false, &FxParams::rvSize },
        { "fx_rvDamp",    "Reverb Damp",  0, 1, 0.45f, 0, {}, false, &FxParams::rvDamp },
        { "fx_rvWidth",   "Reverb Width", 0, 1, 1, 0, {}, false, &FxParams::rvWidth },
        { "fx_rvPre",     "Pre-Delay",    0, 250, 30, 0, {}, false, &FxParams::rvPreDelay, " ms" },
        { "fx_rvMix",     "Reverb Mix",   0, 1, 0.14f, 0, {}, false, &FxParams::rvMix },
        { "fx_master",    "Output",      -36, 12, 0, 0, {}, false, &FxParams::masterGain, " dB" },
        { "fx_mxOn",      "Mixer On",     0, 1, 1, 0, {}, true, &FxParams::mxOn },
        { "fx_mxLowCut",  "Rumble Cut",   20, 150, 35, 50, {}, false, &FxParams::mxLowCut, " Hz" },
        { "fx_mxMono",    "Mono Below",   0, 300, 120, 0, {}, false, &FxParams::mxMonoFreq, " Hz" },
        { "fx_mxTame",    "Tame Harsh",   0, 1, 0.45f, 0, {}, false, &FxParams::mxTame },
        { "fx_mxDeEss",   "De-Ess",       0, 1, 0.35f, 0, {}, false, &FxParams::mxDeEss },
        { "fx_mxAir",     "Smooth Highs",-9, 3, -1.5f, 0, {}, false, &FxParams::mxAir, " dB" },
        { "fx_mxThresh",  "Comp Threshold",-40, 0, -18, 0, {}, false, &FxParams::mxThresh, " dB" },
        { "fx_mxRatio",   "Comp Ratio",   1, 10, 2.5f, 3, {}, false, &FxParams::mxRatio, ":1" },
        { "fx_mxAttack",  "Comp Attack",  0.5f, 100, 20, 15, {}, false, &FxParams::mxAttack, " ms" },
        { "fx_mxRelease", "Comp Release", 20, 1000, 250, 200, {}, false, &FxParams::mxRelease, " ms" },
        { "fx_mxMakeup",  "Comp Makeup",  0, 18, 2, 0, {}, false, &FxParams::mxMakeup, " dB" },
        { "fx_mxCompMix", "Comp Mix",     0, 1, 1, 0, {}, false, &FxParams::mxCompMix },
        { "fx_mxDrive",   "Warmth",       0, 1, 0.1f, 0, {}, false, &FxParams::mxDrive },
        { "fx_mxCeiling", "Limiter Ceiling",-12, 0, -1, 0, {}, false, &FxParams::mxCeiling, " dB" },
        { "fx_mxLimRel",  "Limiter Release",10, 500, 120, 100, {}, false, &FxParams::mxLimRelease, " ms" },
        { "fx_mxOut",     "Mixer Out",   -24, 12, 0, 0, {}, false, &FxParams::mxOut, " dB" },
    };
    return d;
}

const std::vector<EqPreset>& FxChain::eqPresets()
{
    static const std::vector<EqPreset> e {
        { "Flat",                    20,   0, 1000,  0,    0.8f,  0,    20000 },
        { "Brass: Bronze Bite",      60,   1, 1800,  1.5f, 0.8f,  1.0f, 16000 },
        { "Strings: Rosin",          40,   0, 2600, -1.5f, 0.8f,  2.0f, 16000 },
        { "Percussion: Thunder",     25,   3, 450,  -2.5f, 0.7f,  1.0f, 18000 },
        { "Choir: Clear Vowels",     110, -2, 1200,  2,    0.8f,  2,    15000 },
        { "Woodwinds: Breath",       140, -2, 2000,  1.5f, 1.0f,  2.5f, 16000 },
        { "Tutti: Cinematic",        30,   2, 700,  -2,    0.6f,  2,    17000 },
        { "Dark Cavern",             40,   2, 900,  -2,    0.6f, -4,     7000 },
        { "Telephone (Lo-Fi)",       500, -6, 1500,  6,    0.7f, -6,     3500 },
    };
    return e;
}

int FxChain::eqPresetForCategory (const juce::String& cat)
{
    const auto& e = eqPresets();
    for (int i = 0; i < (int) e.size(); ++i)
        if (e[(size_t) i].name.startsWith (cat + ":")) return i;
    return 0;
}

void FxChain::applyMixerPreset (FxParams& f, const MixerPreset& m)
{
    for (auto& kv : mixerPresetValues (m))
        for (auto& d : FxParams::descriptors())
            if (d.id == kv.first) f.*(d.member) = d.clamp (kv.second);
}

ParamValues FxChain::mixerPresetValues (const MixerPreset& m)
{
    return { { "fx_mxOn", 1.0f }, { "fx_mxLowCut", m.lowCut }, { "fx_mxMono", m.monoFreq }, { "fx_mxTame", m.tame },
             { "fx_mxDeEss", m.deEss }, { "fx_mxAir", m.air }, { "fx_mxThresh", m.thresh }, { "fx_mxRatio", m.ratio },
             { "fx_mxAttack", m.attack }, { "fx_mxRelease", m.release }, { "fx_mxMakeup", m.makeup }, { "fx_mxCompMix", m.compMix },
             { "fx_mxDrive", m.drive }, { "fx_mxCeiling", m.ceiling }, { "fx_mxLimRel", m.limRelease }, { "fx_mxOut", m.out } };
}

void FxChain::prepare (double sampleRate, int blockSize)
{
    sr = sampleRate;
    juce::dsp::ProcessSpec mono { sampleRate, (juce::uint32) blockSize, 1 };
    for (auto* arr : { &lowCut, &lowShelf, &mid, &highShelf, &highCut })
        for (auto& f : *arr) { f.prepare (mono); f.reset(); }
    eqDirty = true;

    ensBuf.setSize (2, (int) (sampleRate * 0.08) + 4);
    ensBuf.clear();
    ensWrite = 0;
    for (size_t i = 0; i < ensPhase.size(); ++i) ensPhase[i] = (float) i / (float) ensPhase.size();

    chorus.prepare ({ sampleRate, (juce::uint32) blockSize, 2 });
    chorus.setCentreDelay (12.0f);

    dlBuf.setSize (2, (int) (sampleRate * 4.5) + 4);
    dlBuf.clear();
    dlWrite = 0;
    dlTimeSmooth.reset (sampleRate, 0.15);

    ecBuf.setSize (2, (int) (sampleRate * 4.5) + 4);
    ecBuf.clear();
    ecWrite = 0;
    ecLpL = ecLpR = ecHpL = ecHpR = ecWowPh = ecFlutPh = 0;
    ecTimeSmooth.reset (sampleRate, 0.25);
    mixer.prepare (sampleRate);

    preBuf.setSize (2, (int) (sampleRate * 0.3) + 4);
    preBuf.clear();
    preWrite = 0;
    reverb.setSampleRate (sampleRate);
    reverb.reset();
    wet.setSize (2, blockSize);
}

void FxChain::reset()
{
    ensBuf.clear(); dlBuf.clear(); preBuf.clear(); ecBuf.clear();
    ecLpL = ecLpR = ecHpL = ecHpR = 0;
    reverb.reset(); chorus.reset(); mixer.reset();
    for (auto* arr : { &lowCut, &lowShelf, &mid, &highShelf, &highCut })
        for (auto& f : *arr) f.reset();
}

void FxChain::updateEq (const FxParams& p)
{
    using C = juce::dsp::IIR::Coefficients<float>;
    const float ny = (float) sr * 0.45f;
    auto lc = C::makeHighPass (sr, juce::jlimit (10.0f, ny, p.eqLowCut), 0.707f);
    auto ls = C::makeLowShelf (sr, 220.0f, 0.7f, juce::Decibels::decibelsToGain (p.eqLowGain));
    auto pk = C::makePeakFilter (sr, juce::jlimit (20.0f, ny, p.eqMidFreq), p.eqMidQ, juce::Decibels::decibelsToGain (p.eqMidGain));
    auto hs = C::makeHighShelf (sr, juce::jmin (6000.0f, ny), 0.7f, juce::Decibels::decibelsToGain (p.eqHighGain));
    auto hc = C::makeLowPass (sr, juce::jlimit (200.0f, ny, p.eqHighCut), 0.707f);
    for (int c = 0; c < 2; ++c)
    {
        *lowCut[(size_t) c].coefficients = *lc;
        *lowShelf[(size_t) c].coefficients = *ls;
        *mid[(size_t) c].coefficients = *pk;
        *highShelf[(size_t) c].coefficients = *hs;
        *highCut[(size_t) c].coefficients = *hc;
    }
    lastEq = p;
    eqDirty = false;
}

void FxChain::process (juce::AudioBuffer<float>& buf, const FxParams& p, double bpm, bool fxEnabled)
{
    const int n = buf.getNumSamples();
    if (buf.getNumChannels() < 2 || n == 0) return;
    float* L = buf.getWritePointer (0);
    float* R = buf.getWritePointer (1);

    if (fxEnabled)
    {
        // ---------------- EQ
        if (p.eqOn > 0.5f)
        {
            if (eqDirty || p.eqLowCut != lastEq.eqLowCut || p.eqLowGain != lastEq.eqLowGain || p.eqMidFreq != lastEq.eqMidFreq
                || p.eqMidGain != lastEq.eqMidGain || p.eqMidQ != lastEq.eqMidQ || p.eqHighGain != lastEq.eqHighGain || p.eqHighCut != lastEq.eqHighCut)
                updateEq (p);
            for (int c = 0; c < 2; ++c)
            {
                float* d = buf.getWritePointer (c);
                for (int i = 0; i < n; ++i)
                {
                    float x = d[i];
                    x = lowCut[(size_t) c].processSample (x);
                    x = lowShelf[(size_t) c].processSample (x);
                    x = mid[(size_t) c].processSample (x);
                    x = highShelf[(size_t) c].processSample (x);
                    x = highCut[(size_t) c].processSample (x);
                    d[i] = x;
                }
            }
        }

        // ---------------- Unison / ensemble: detuned modulated delay voices spread across the stereo field
        if (p.uniOn > 0.5f)
        {
            const int voices = juce::jlimit (2, 6, (int) std::round (p.uniVoices));
            const int size = ensBuf.getNumSamples();
            float* eL = ensBuf.getWritePointer (0);
            float* eR = ensBuf.getWritePointer (1);
            const float baseMs = 8.0f, depthMs = 0.5f + p.uniDetune * 5.0f;
            for (int i = 0; i < n; ++i)
            {
                eL[ensWrite] = L[i];
                eR[ensWrite] = R[i];
                float outL = 0, outR = 0;
                for (int v = 0; v < voices; ++v)
                {
                    auto& ph = ensPhase[(size_t) v];
                    ph += (0.13f + 0.11f * (float) v) / (float) sr;
                    if (ph >= 1.0f) ph -= 1.0f;
                    const float dMs = baseMs + (float) v * 3.0f + depthMs * (0.5f + 0.5f * std::sin (ph * juce::MathConstants<float>::twoPi));
                    float rp = (float) ensWrite - dMs * 0.001f * (float) sr;
                    while (rp < 0) rp += (float) size;
                    const int i0 = (int) rp;
                    const float fr = rp - (float) i0;
                    const int i1 = (i0 + 1) % size;
                    const float sL = eL[i0] + fr * (eL[i1] - eL[i0]);
                    const float sR = eR[i0] + fr * (eR[i1] - eR[i0]);
                    const float pan = 0.5f + 0.5f * p.uniWidth * ((float) v / (float) (voices - 1) * 2.0f - 1.0f);
                    const float m = 0.5f * (sL + sR);
                    outL += m * (1.0f - pan);
                    outR += m * pan;
                }
                const float g = 2.0f / (float) voices;
                L[i] = L[i] * (1.0f - p.uniMix * 0.5f) + outL * g * p.uniMix;
                R[i] = R[i] * (1.0f - p.uniMix * 0.5f) + outR * g * p.uniMix;
                ensWrite = (ensWrite + 1) % size;
            }
        }

        // ---------------- Chorus
        if (p.chOn > 0.5f)
        {
            chorus.setRate (p.chRate);
            chorus.setDepth (p.chDepth);
            chorus.setFeedback (0.1f);
            chorus.setMix (p.chMix);
            juce::dsp::AudioBlock<float> block (buf);
            chorus.process (juce::dsp::ProcessContextReplacing<float> (block));
        }

        // ---------------- Delay
        if (p.dlOn > 0.5f)
        {
            const double secs = p.dlSync > 0.5f ? FxParams::delaySyncBeats ((int) p.dlTime) * 60.0 / juce::jmax (20.0, bpm)
                                                 : p.dlMs * 0.001;
            dlTimeSmooth.setTargetValue ((float) juce::jlimit (0.005, 4.0, secs) * (float) sr);
            const int size = dlBuf.getNumSamples();
            float* dL = dlBuf.getWritePointer (0);
            float* dR = dlBuf.getWritePointer (1);
            const float tone = 0.05f + p.dlTone * 0.9f;
            const bool pp = p.dlPingPong > 0.5f;
            for (int i = 0; i < n; ++i)
            {
                float rp = (float) dlWrite - dlTimeSmooth.getNextValue();
                while (rp < 0) rp += (float) size;
                const int i0 = (int) rp;
                const float fr = rp - (float) i0;
                const int i1 = (i0 + 1) % size;
                const float yL = dL[i0] + fr * (dL[i1] - dL[i0]);
                const float yR = dR[i0] + fr * (dR[i1] - dR[i0]);
                dlLpL += tone * (yL - dlLpL);
                dlLpR += tone * (yR - dlLpR);
                if (pp)
                {
                    dL[dlWrite] = 0.5f * (L[i] + R[i]) + dlLpR * p.dlFeedback;
                    dR[dlWrite] = dlLpL * p.dlFeedback;
                }
                else
                {
                    dL[dlWrite] = L[i] + dlLpL * p.dlFeedback;
                    dR[dlWrite] = R[i] + dlLpR * p.dlFeedback;
                }
                L[i] += yL * p.dlMix;
                R[i] += yR * p.dlMix;
                dlWrite = (dlWrite + 1) % size;
            }
        }

        // ---------------- Echo: tape-style, wow & flutter, darkening saturated repeats
        if (p.ecOn > 0.5f)
        {
            const double secs = p.ecSync > 0.5f ? FxParams::delaySyncBeats ((int) p.ecTime) * 60.0 / juce::jmax (20.0, bpm)
                                                 : p.ecMs * 0.001;
            ecTimeSmooth.setTargetValue ((float) juce::jlimit (0.01, 3.9, secs) * (float) sr);
            const int size = ecBuf.getNumSamples();
            float* eL = ecBuf.getWritePointer (0);
            float* eR = ecBuf.getWritePointer (1);
            const float tone = 0.04f + p.ecTone * 0.8f;
            const float fb = juce::jlimit (0.0f, 1.1f, p.ecFeedback);
            const float spread = p.ecSpread * 0.018f * (float) sr;
            const float wowDepth = p.ecWow * 0.0035f * (float) sr, flutDepth = p.ecWow * 0.0004f * (float) sr;
            const float wowInc = 0.55f / (float) sr, flutInc = 6.5f / (float) sr;
            auto readAt = [size] (const float* b, float rp)
            {
                while (rp < 0) rp += (float) size;
                const int i0 = (int) rp % size;
                const float fr = rp - std::floor (rp);
                const int i1 = (i0 + 1) % size;
                return b[i0] + fr * (b[i1] - b[i0]);
            };
            for (int i = 0; i < n; ++i)
            {
                ecWowPh += wowInc; if (ecWowPh >= 1.0f) ecWowPh -= 1.0f;
                ecFlutPh += flutInc; if (ecFlutPh >= 1.0f) ecFlutPh -= 1.0f;
                const float mod = wowDepth * (0.5f + 0.5f * std::sin (ecWowPh * juce::MathConstants<float>::twoPi))
                                + flutDepth * std::sin (ecFlutPh * juce::MathConstants<float>::twoPi);
                const float base = ecTimeSmooth.getNextValue();
                const float yL = readAt (eL, (float) ecWrite - base - mod);
                const float yR = readAt (eR, (float) ecWrite - base - mod - spread);
                ecLpL += tone * (yL - ecLpL);
                ecLpR += tone * (yR - ecLpR);
                ecHpL += 0.004f * (ecLpL - ecHpL);
                ecHpR += 0.004f * (ecLpR - ecHpR);
                const float wL = ecLpL - ecHpL, wR = ecLpR - ecHpR;
                const float in = 0.5f * (L[i] + R[i]);
                eL[ecWrite] = std::tanh (in + wR * fb * 0.35f + wL * fb * 0.65f);
                eR[ecWrite] = std::tanh (in + wL * fb * 0.35f + wR * fb * 0.65f);
                L[i] = L[i] * (1.0f - p.ecMix * 0.3f) + wL * p.ecMix;
                R[i] = R[i] * (1.0f - p.ecMix * 0.3f) + wR * p.ecMix;
                ecWrite = (ecWrite + 1) % size;
            }
        }

        // ---------------- Reverb with pre-delay
        if (p.rvOn > 0.5f)
        {
            if (wet.getNumSamples() < n) wet.setSize (2, n, false, false, true);
            const int size = preBuf.getNumSamples();
            const int pre = juce::jlimit (0, size - 1, (int) (p.rvPreDelay * 0.001f * (float) sr));
            float* pL = preBuf.getWritePointer (0);
            float* pR = preBuf.getWritePointer (1);
            float* wL = wet.getWritePointer (0);
            float* wR = wet.getWritePointer (1);
            for (int i = 0; i < n; ++i)
            {
                pL[preWrite] = L[i];
                pR[preWrite] = R[i];
                const int rp = (preWrite - pre + size) % size;
                wL[i] = pL[rp];
                wR[i] = pR[rp];
                preWrite = (preWrite + 1) % size;
            }
            juce::Reverb::Parameters rp;
            rp.roomSize = 0.5f + p.rvSize * 0.49f;
            rp.damping = p.rvDamp;
            rp.width = p.rvWidth;
            rp.wetLevel = 1.0f;
            rp.dryLevel = 0.0f;
            rp.freezeMode = 0.0f;
            reverb.setParameters (rp);
            reverb.processStereo (wL, wR, n);
            const float wetG = p.rvMix * 0.6f, dryG = 1.0f - p.rvMix * 0.35f;
            for (int i = 0; i < n; ++i)
            {
                L[i] = L[i] * dryG + wL[i] * wetG;
                R[i] = R[i] * dryG + wR[i] * wetG;
            }
        }
    }

    const float g = juce::Decibels::decibelsToGain (p.masterGain);
    if (p.mxOn > 0.5f)
    {
        // The mixer's look-ahead limiter is the safety stage.
        buf.applyGain (0, n, g);
        mixer.process (L, R, n, p);
    }
    else
    {
        mixer.process (L, R, n, p); // keeps its meters at zero
        for (int i = 0; i < n; ++i)
        {
            // gentle soft clip for safety
            L[i] = std::tanh (L[i] * g);
            R[i] = std::tanh (R[i] * g);
        }
    }
}
} // namespace arp
