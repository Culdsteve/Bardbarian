#include "Mixer.h"
#include "FxChain.h"

namespace arp
{
const std::vector<MixerPreset>& Mixer::presets()
{
    //  name, description,                                         lowCut mono  tame  deEss  air   thr   ratio att  rel  makeup mix   drive ceil  limRel out
    static const std::vector<MixerPreset> p {
        { "Battle Master",      "Glued, punchy orchestra; brass bite kept, peaks caught", 30, 110, 0.35f,0.25f, -0.5f,-20, 2.5f, 25,  220, 3,   0.85f,0.15f,-1.0f, 120, 0 },
        { "Thunder Hall",       "Big drums and low brass, wide and safe",     25,  130, 0.3f, 0.2f,  0.0f, -24, 3.0f, 35,  300, 3,   0.6f, 0.1f, -1.0f, 160, 0 },
        { "Transparent Safety", "Only catches peaks: rumble cut + limiter",  25,  0,   0.0f, 0.0f,  0,   -6,   1.5f, 20,  200, 0,   1.0f, 0.0f, -1.0f, 120, 0 },
        { "Gentle Glue",        "Light 2:1 glue, soft highs",                 30,  100, 0.2f, 0.15f, -0.5f,-20, 2.0f, 30,  250, 2,   1.0f, 0.05f,-1.0f, 150, 0 },
        { "Ear-Safe Ambient",   "Tames 3 kHz harshness and glassy sparkle",   35,  120, 0.45f,0.35f, -1.5f,-18, 2.5f, 20,  250, 2,   1.0f, 0.1f, -1.0f, 120, 0 },
        { "Soft & Warm (Late Night)", "Quiet, dark, round: easy for long sessions", 40, 140, 0.6f, 0.5f, -4.5f, -24, 3.0f, 25, 300, 3, 1.0f, 0.25f, -3.0f, 200, -3 },
        { "Crystal Bell Tamer", "For bells, celesta, glass: strong de-ess",   80,  150, 0.55f,0.8f,  -3.0f,-20, 2.5f, 5,   180, 2,   1.0f, 0.05f,-1.0f, 100, 0 },
        { "Headphone Comfort",  "Mono bass, smooth top, no hard transients",  35,  200, 0.5f, 0.5f,  -2.5f,-22, 3.0f, 10,  220, 3,   0.8f, 0.1f, -2.0f, 150, -1 },
        { "Wide Cinematic",     "Parallel compression for big pads",          25,  90,  0.3f, 0.25f, 0.5f, -26, 4.0f, 40,  400, 4,   0.5f, 0.1f, -1.0f, 200, 0 },
        { "Loud & Safe",        "Louder, but the limiter never clips",        35,  120, 0.4f, 0.35f, -1.0f,-16, 4.0f, 8,   150, 5,   1.0f, 0.15f,-0.8f, 80,  0 },
        { "Choir Smoother",     "Smooths vowels and breathy hiss",            90,  130, 0.5f, 0.6f,  -2.0f,-20, 2.5f, 15,  260, 2,   1.0f, 0.05f,-1.0f, 140, 0 },
        { "Lo-Fi Cassette Calm","Dark, saturated and very relaxed",           60,  160, 0.7f, 0.7f,  -8.0f,-22, 3.0f, 30,  350, 3,   1.0f, 0.45f,-2.0f, 200, -2 },
    };
    return p;
}

void Mixer::prepare (double sampleRate)
{
    sr = sampleRate;
    juce::dsp::ProcessSpec mono { sampleRate, 512, 1 };
    for (auto* arr : { &hp, &air })
        for (auto& f : *arr) { f.prepare (mono); f.reset(); }
    lastLowCut = -1;
    lastAir = 1000;
    for (int c = 0; c < 2; ++c)
    {
        harsh[(size_t) c].set (sr, 3400.0, 0.9);
        sib[(size_t) c].set (sr, 7500.0, 1.1);
    }
    harshDet.set (sr, 3400.0, 0.9);
    sibDet.set (sr, 7500.0, 1.1);
    laLen = juce::jmax (8, (int) std::round (0.0015 * sr));
    laL.assign ((size_t) laLen, 0.0f);
    laR.assign ((size_t) laLen, 0.0f);
    laReq.assign ((size_t) laLen, 1.0f);
    reset();
}

void Mixer::reset()
{
    for (auto* arr : { &hp, &air })
        for (auto& f : *arr) f.reset();
    for (auto& s : harsh) s.clear();
    for (auto& s : sib) s.clear();
    harshDet.clear(); sibDet.clear();
    harshEnv = sibEnv = harshCut = sibCut = 0;
    sideLp = 0;
    compEnvDb = 0;
    std::fill (laL.begin(), laL.end(), 0.0f);
    std::fill (laR.begin(), laR.end(), 0.0f);
    std::fill (laReq.begin(), laReq.end(), 1.0f);
    laPos = 0;
    limGain = 1.0f;
}

void Mixer::process (float* L, float* R, int n, const FxParams& p)
{
    if (p.mxOn < 0.5f || n <= 0) { compGr.store (0); limGr.store (0); return; }
    using C = juce::dsp::IIR::Coefficients<float>;
    const float ny = (float) sr * 0.45f;

    if (p.mxLowCut != lastLowCut)
    {
        auto c = C::makeHighPass (sr, juce::jlimit (10.0f, ny, p.mxLowCut), 0.707f);
        for (auto& f : hp) *f.coefficients = *c;
        lastLowCut = p.mxLowCut;
    }
    if (p.mxAir != lastAir)
    {
        auto c = C::makeHighShelf (sr, juce::jmin (9000.0f, ny), 0.7f, juce::Decibels::decibelsToGain (p.mxAir));
        for (auto& f : air) *f.coefficients = *c;
        lastAir = p.mxAir;
    }

    const float monoA = p.mxMonoFreq > 20.0f ? 1.0f - std::exp (-juce::MathConstants<float>::twoPi * p.mxMonoFreq / (float) sr) : 0.0f;
    const float envAtt = std::exp (-1.0f / (0.002f * (float) sr));
    const float envRel = std::exp (-1.0f / (0.080f * (float) sr));
    const float cutSmooth = 1.0f - std::exp (-1.0f / (0.004f * (float) sr));
    const float tame = juce::jlimit (0.0f, 1.0f, p.mxTame), deEss = juce::jlimit (0.0f, 1.0f, p.mxDeEss);
    const float tameThr = -18.0f - 16.0f * tame, tameMax = 12.0f * tame;
    const float sibThr = -24.0f - 14.0f * deEss, sibMax = 10.0f * deEss;

    const float cAtt = std::exp (-1.0f / (juce::jmax (0.1f, p.mxAttack) * 0.001f * (float) sr));
    const float cRel = std::exp (-1.0f / (juce::jmax (5.0f, p.mxRelease) * 0.001f * (float) sr));
    const float thr = p.mxThresh, ratio = juce::jmax (1.0f, p.mxRatio), knee = 6.0f;
    const float makeup = juce::Decibels::decibelsToGain (p.mxMakeup);
    const float compMix = juce::jlimit (0.0f, 1.0f, p.mxCompMix);
    const float drive = juce::jlimit (0.0f, 1.0f, p.mxDrive);
    const float trim = juce::Decibels::decibelsToGain (p.mxOut);
    const float ceiling = juce::Decibels::decibelsToGain (juce::jlimit (-24.0f, 0.0f, p.mxCeiling));
    const float limRel = std::exp (-1.0f / (juce::jmax (5.0f, p.mxLimRelease) * 0.001f * (float) sr));
    const float limAtt = 1.0f - std::exp (-4.0f / (float) laLen);

    float minComp = 0.0f, minLim = 1.0f;
    for (int i = 0; i < n; ++i)
    {
        float l = L[i], r = R[i];

        // rumble cut
        l = hp[0].processSample (l);
        r = hp[1].processSample (r);

        // bass mono: high-pass the side signal
        if (monoA > 0)
        {
            const float m = 0.5f * (l + r);
            float s = 0.5f * (l - r);
            sideLp += monoA * (s - sideLp);
            s -= sideLp;
            l = m + s;
            r = m - s;
        }

        // dynamic harshness tamer + de-esser (detect on mid, cut both channels)
        if (tame > 0 || deEss > 0)
        {
            const float mid = 0.5f * (l + r);
            const float hb = std::abs (harshDet.band (mid));
            const float sb = std::abs (sibDet.band (mid));
            harshEnv = hb > harshEnv ? envAtt * harshEnv + (1 - envAtt) * hb : envRel * harshEnv + (1 - envRel) * hb;
            sibEnv = sb > sibEnv ? envAtt * sibEnv + (1 - envAtt) * sb : envRel * sibEnv + (1 - envRel) * sb;
            const float hOver = juce::Decibels::gainToDecibels (harshEnv, -100.0f) - tameThr;
            const float sOver = juce::Decibels::gainToDecibels (sibEnv, -100.0f) - sibThr;
            const float hCutDb = tame > 0 ? juce::jlimit (0.0f, tameMax, hOver * 0.6f) : 0.0f;
            const float sCutDb = deEss > 0 ? juce::jlimit (0.0f, sibMax, sOver * 0.7f) : 0.0f;
            harshCut += cutSmooth * ((1.0f - juce::Decibels::decibelsToGain (-hCutDb)) - harshCut);
            sibCut += cutSmooth * ((1.0f - juce::Decibels::decibelsToGain (-sCutDb)) - sibCut);
            l -= harshCut * harsh[0].band (l);
            r -= harshCut * harsh[1].band (r);
            l -= sibCut * sib[0].band (l);
            r -= sibCut * sib[1].band (r);
        }

        // smooth highs
        l = air[0].processSample (l);
        r = air[1].processSample (r);

        // soft-knee compressor, stereo linked, parallel mix
        {
            const float lvl = juce::Decibels::gainToDecibels (juce::jmax (std::abs (l), std::abs (r)), -120.0f);
            const float over = lvl - thr;
            float gr = 0.0f;
            if (2.0f * over <= -knee) gr = 0.0f;
            else if (2.0f * std::abs (over) <= knee) gr = (1.0f / ratio - 1.0f) * (over + knee * 0.5f) * (over + knee * 0.5f) / (2.0f * knee);
            else gr = (1.0f / ratio - 1.0f) * over;
            compEnvDb = gr < compEnvDb ? cAtt * compEnvDb + (1 - cAtt) * gr : cRel * compEnvDb + (1 - cRel) * gr;
            const float g = juce::Decibels::decibelsToGain (compEnvDb) * makeup;
            l = l * (1.0f - compMix) + l * g * compMix;
            r = r * (1.0f - compMix) + r * g * compMix;
            minComp = juce::jmin (minComp, compEnvDb);
        }

        // warmth
        if (drive > 0)
        {
            const float k = 1.0f + 2.0f * drive;
            l = (1.0f - drive) * l + drive * std::tanh (l * k) / k * (1.0f + 0.5f * drive);
            r = (1.0f - drive) * r + drive * std::tanh (r * k) / k * (1.0f + 0.5f * drive);
        }

        l *= trim;
        r *= trim;

        // look-ahead limiter
        const float pk = juce::jmax (std::abs (l), std::abs (r));
        const float req = pk > ceiling ? ceiling / pk : 1.0f;
        float target = req;   // window = the delayed sample about to leave + everything up to now
        for (int j = 0; j < laLen; ++j) target = juce::jmin (target, laReq[(size_t) j]);
        if (target < limGain) limGain += limAtt * (target - limGain);
        else limGain = limRel * limGain + (1.0f - limRel) * target;
        const float dl = laL[(size_t) laPos], dr = laR[(size_t) laPos];
        const float g = juce::jmin (limGain, laReq[(size_t) laPos]);  // never let the leaving sample exceed the ceiling
        laReq[(size_t) laPos] = req;
        laL[(size_t) laPos] = l;
        laR[(size_t) laPos] = r;
        laPos = (laPos + 1) % laLen;
        L[i] = juce::jlimit (-ceiling, ceiling, dl * g);
        R[i] = juce::jlimit (-ceiling, ceiling, dr * g);
        minLim = juce::jmin (minLim, limGain);
    }
    compGr.store (minComp);
    limGr.store (juce::Decibels::gainToDecibels (minLim, -60.0f));
}
} // namespace arp
