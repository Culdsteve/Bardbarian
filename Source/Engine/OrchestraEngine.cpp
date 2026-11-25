// Bardbarian Orchestra - synthesis engine
// Everything here is synthesized from oscillators, filters and resonators: no samples.

#include "OrchestraEngine.h"

#include <algorithm>
#include <cmath>
#include <cstring>

namespace bard
{

namespace
{
constexpr float kPi = 3.14159265358979f;
constexpr float kTwoPi = 6.28318530717959f;

inline float clampf (float v, float lo, float hi) { return v < lo ? lo : (v > hi ? hi : v); }
inline float dbToGain (float db) { return db <= -59.9f ? 0.0f : std::pow (10.0f, db / 20.0f); }
inline float midiToHz (float note) { return 440.0f * std::pow (2.0f, (note - 69.0f) / 12.0f); }
inline float onePoleCoef (float timeSec, float sr) { return timeSec <= 0.0f ? 0.0f : std::exp (-1.0f / (timeSec * sr)); }

// Deterministic white noise (renders are bit-for-bit repeatable)
struct Rng
{
    uint32_t s = 0x9E3779B9u;
    void seed (uint32_t v) { s = v ? v : 0x1234567u; }
    inline float next() // -1..1
    {
        s ^= s << 13; s ^= s >> 17; s ^= s << 5;
        return (float) (int32_t) s * (1.0f / 2147483648.0f);
    }
    inline float uni() { return 0.5f * (next() + 1.0f); }
};

// Topology-preserving-transform state variable filter (Zavalishin)
struct Svf
{
    float g = 0, k = 1, a1 = 0, a2 = 0, a3 = 0, ic1 = 0, ic2 = 0;
    void set (float fc, float q, float sr)
    {
        fc = clampf (fc, 10.0f, 0.47f * sr);
        g = std::tan (kPi * fc / sr);
        k = 1.0f / std::max (0.05f, q);
        a1 = 1.0f / (1.0f + g * (g + k));
        a2 = g * a1;
        a3 = g * a2;
    }
    inline void tick (float x, float& lp, float& bp)
    {
        float v3 = x - ic2;
        float v1 = a1 * ic1 + a2 * v3;
        float v2 = ic2 + a2 * ic1 + a3 * v3;
        ic1 = 2.0f * v1 - ic1;
        ic2 = 2.0f * v2 - ic2;
        lp = v2; bp = v1;
    }
    inline float lp (float x) { float l, b; tick (x, l, b); return l; }
    inline float bp (float x) { float l, b; tick (x, l, b); return b; }
    void clear() { ic1 = ic2 = 0; }
};

inline float polyBlep (float t, float dt)
{
    if (t < dt) { t /= dt; return t + t - t * t - 1.0f; }
    if (t > 1.0f - dt) { t = (t - 1.0f) / dt; return t * t + t + t + 1.0f; }
    return 0.0f;
}

// ===========================================================================
// BRASS
// ===========================================================================
struct BrassPreset
{
    int unison;
    float detuneCents;      // total spread across unison voices
    float driftCents;       // slow random ensemble drift
    float sawLevel, pulseLevel, pulseWidth;
    float baseHarmonic;     // filter cutoff as multiple of note frequency at mf
    float envToCutoffOct;   // how much louder playing opens the filter
    float resonance;
    float formant1, formant2, formantQ, formantGain1, formantGain2;
    float breath, breathFreq;
    float attackMs, decayMs, sustain, releaseMs;
    float scoopCents, blatNoise, blatCutoffOct;
    float vibratoCents, vibratoHz;
    float drive;
    float stereoSpread;
    float outputGain;
};

// Horns: dark, round.  Trumpets: bright, edgy.  Trombones: buzzy.  Tuba: deep, soft-edged.
const BrassPreset kBrass[4] = {
    // unison det  drift saw   pulse pw    harm  envOct res   f1    f2     fQ   fg1  fg2  breath bFreq  att  dec  sus  rel  scoop blat bOct vib  vHz  drive spread gain
    {  5,     16.f, 4.f, 0.85f, 0.25f, 0.42f, 3.2f, 1.6f, 0.75f, 400.f, 1000.f, 2.2f, 1.1f, 0.5f, 0.040f, 1800.f, 95.f, 260.f, 0.86f, 260.f, 90.f, 0.25f, 1.0f, 5.f, 4.9f, 1.3f, 0.55f, 0.80f },
    {  3,     10.f, 3.f, 0.70f, 0.55f, 0.30f, 7.5f, 2.0f, 0.95f, 1250.f, 2700.f, 2.6f, 1.0f, 1.0f, 0.030f, 3600.f, 40.f, 180.f, 0.80f, 150.f, 70.f, 0.45f, 1.4f, 7.f, 5.6f, 2.2f, 0.45f, 1.15f },
    {  4,     12.f, 3.f, 0.60f, 0.70f, 0.22f, 5.0f, 1.8f, 1.15f, 520.f, 1350.f, 2.8f, 1.2f, 1.1f, 0.035f, 2400.f, 60.f, 220.f, 0.84f, 190.f, 80.f, 0.55f, 1.3f, 3.f, 5.0f, 3.2f, 0.35f, 0.50f },
    {  3,      9.f, 2.f, 0.90f, 0.20f, 0.45f, 2.6f, 1.3f, 0.70f, 230.f, 620.f,  1.8f, 1.2f, 0.4f, 0.030f, 900.f,  80.f, 300.f, 0.88f, 240.f, 60.f, 0.20f, 0.8f, 2.f, 4.5f, 1.2f, 0.20f, 0.78f },
};

struct ChannelState
{
    float cc1 = 100.0f / 127.0f, cc7 = 100.0f / 127.0f, cc11 = 1.0f;
    // smoothed
    float sCc1 = cc1, sCc7 = cc7, sCc11 = cc11;
    void resetControllers() { cc1 = 100.0f / 127.0f; cc7 = 100.0f / 127.0f; cc11 = 1.0f; }
};

struct BrassVoice
{
    static constexpr int kMaxUnison = 5;
    bool active = false, released = false;
    int note = 0;
    float vel01 = 0, velAmp = 0;
    bool marcato = false;
    uint64_t age = 0;

    // envelope
    int stage = 0; // 0 attack, 1 decay, 2 sustain, 3 release
    float env = 0, attackCoef = 0, decayCoef = 0, releaseCoef = 0, sustainLevel = 0, attackTarget = 1.25f;

    float phase[kMaxUnison] {};
    float detune[kMaxUnison] {};   // cents
    float gainL[kMaxUnison] {}, gainR[kMaxUnison] {};
    float driftPhase[kMaxUnison] {}, driftRate[kMaxUnison] {};

    Svf lp1[2], lp2[2], f1[2], f2[2];
    Svf breathBp, blatBp;
    float timeSec = 0;
    float blatEnv = 0, scoopEnv = 0;
    float dcL = 0, dcR = 0, dcInL = 0, dcInR = 0;
};

class BrassSection
{
public:
    void prepare (int presetIndex, float sampleRate, uint32_t seed)
    {
        pre = &kBrass[presetIndex];
        sr = sampleRate;
        rngSeed = seed;
        reset();
    }

    void reset()
    {
        for (auto& v : voices) v = BrassVoice();
        rng.seed (rngSeed);
        ch = ChannelState();
        ageCounter = 0;
    }

    void setParams (const InstrumentParams& p) { params = p; }
    ChannelState& channel() { return ch; }

    void noteOn (int note, int velocity)
    {
        BrassVoice* v = nullptr;
        for (auto& x : voices) if (x.active && x.note == note) { v = &x; break; }       // retrigger same pitch
        if (! v) for (auto& x : voices) if (! x.active) { v = &x; break; }
        if (! v)
        {   // steal: oldest released, else oldest
            uint64_t best = UINT64_MAX;
            for (auto& x : voices) if (x.released && x.age < best) { best = x.age; v = &x; }
            if (! v) for (auto& x : voices) if (x.age < best) { best = x.age; v = &x; }
        }
        startVoice (*v, note, velocity);
    }

    void noteOff (int note)
    {
        for (auto& v : voices)
            if (v.active && ! v.released && v.note == note)
            {
                v.released = true;
                v.stage = 3;
            }
    }

    void allNotesOff()
    {
        for (auto& v : voices) if (v.active) { v.released = true; v.stage = 3; }
    }

    // adds into L/R
    void render (float* L, float* R, int n)
    {
        const float ccSmooth = 1.0f - onePoleCoef (0.012f, sr);
        for (int i = 0; i < n; i += kCtrl)
        {
            const int len = std::min (kCtrl, n - i);
            // advance controller smoothing at control rate
            for (int k = 0; k < len; ++k)
            {
                ch.sCc1 += (ch.cc1 - ch.sCc1) * ccSmooth;
                ch.sCc7 += (ch.cc7 - ch.sCc7) * ccSmooth;
                ch.sCc11 += (ch.cc11 - ch.sCc11) * ccSmooth;
            }
            for (auto& v : voices)
                if (v.active) renderVoice (v, L + i, R + i, len);
        }
    }

private:
    static constexpr int kVoices = 12;
    static constexpr int kCtrl = 16;

    void startVoice (BrassVoice& v, int note, int velocity)
    {
        const bool retrigger = v.active && v.note == note;
        const float prevEnv = retrigger ? v.env : 0.0f;
        if (! retrigger)
        {
            v = BrassVoice();
            // per-pitch deterministic unison layout: a repeated loop sounds the same every pass
            Rng rng;
            rng.seed (rngSeed ^ ((uint32_t) note * 2654435761u));
            const int N = pre->unison;
            for (int u = 0; u < N; ++u)
            {
                v.phase[u] = rng.uni();
                const float pos = N > 1 ? (float) u / (float) (N - 1) * 2.0f - 1.0f : 0.0f;
                v.detune[u] = pos * 0.5f * pre->detuneCents + rng.next() * 1.5f;
                const float pan = clampf (pos * pre->stereoSpread, -1.0f, 1.0f);
                const float a = (pan + 1.0f) * 0.25f * kPi;
                v.gainL[u] = std::cos (a) / std::sqrt ((float) N);
                v.gainR[u] = std::sin (a) / std::sqrt ((float) N);
                v.driftPhase[u] = rng.uni();
                v.driftRate[u] = 0.08f + 0.25f * rng.uni();
            }
        }
        v.active = true;
        v.released = false;
        v.note = note;
        v.age = ++ageCounter;
        v.vel01 = velocity / 127.0f;
        v.velAmp = 0.22f + 0.78f * std::pow (v.vel01, 1.4f);
        v.marcato = velocity > 110;
        v.timeSec = 0;
        v.stage = 0;
        v.env = prevEnv;

        const float atkMul = std::pow (2.0f, (params.attack - 0.5f) * 4.0f);
        const float relMul = std::pow (2.0f, (params.release - 0.5f) * 3.0f);
        float atk = pre->attackMs * atkMul * (v.marcato ? 0.35f : 1.0f) * (1.15f - 0.3f * v.vel01);
        v.attackCoef = onePoleCoef (atk * 0.001f, sr);
        v.attackTarget = v.marcato ? 1.45f : 1.2f;
        v.decayCoef = onePoleCoef ((v.marcato ? 0.6f : 1.0f) * pre->decayMs * 0.001f, sr);
        v.sustainLevel = pre->sustain * (v.marcato ? 0.72f : 1.0f);
        v.releaseCoef = onePoleCoef (pre->releaseMs * relMul * 0.001f, sr);

        if (v.marcato)
        {
            const float m = (velocity - 110) / 17.0f; // 0..1
            v.blatEnv = 0.6f + 0.4f * m;
            v.scoopEnv = 1.0f;
        }
        else
        {
            v.blatEnv = 0.0f;
            v.scoopEnv = 0.18f; // tiny natural lip scoop on every attack
        }
    }

    void renderVoice (BrassVoice& v, float* L, float* R, int n)
    {
        const BrassPreset& p = *pre;
        const int N = p.unison;
        const float noteHz = midiToHz ((float) v.note);

        // ---------- control-rate computations ----------
        const float cc1 = ch.sCc1;
        const float dyn = clampf (v.env, 0.0f, 1.3f) * (0.35f + 0.65f * v.vel01);
        const float brightOct = (params.brightness - 0.5f) * 2.4f;
        const float cc1Oct = (cc1 - 0.6f) * 2.2f;
        const float blatOct = p.blatCutoffOct * v.blatEnv;
        float fc = noteHz * p.baseHarmonic * std::pow (2.0f, brightOct + cc1Oct + p.envToCutoffOct * (dyn - 0.7f) + blatOct);
        fc = clampf (fc, std::max (90.0f, noteHz * 1.05f), 16000.0f);
        for (int s = 0; s < 2; ++s)
        {
            v.lp1[s].set (fc, p.resonance, sr);
            v.lp2[s].set (fc * 1.35f, 0.6f, sr);
        }
        const float fShift = std::pow (2.0f, (cc1 - 0.6f) * 0.45f + (params.brightness - 0.5f) * 0.3f + 0.15f * v.blatEnv);
        for (int s = 0; s < 2; ++s)
        {
            v.f1[s].set (p.formant1 * fShift, p.formantQ, sr);
            v.f2[s].set (p.formant2 * fShift, p.formantQ, sr);
        }
        v.breathBp.set (p.breathFreq * fShift, 1.2f, sr);
        v.blatBp.set (std::min (noteHz * 5.0f, 5000.0f), 1.8f, sr);

        // vibrato (delayed onset) and scoop are evaluated at control rate
        float vib = 0.0f;
        if (v.timeSec > 0.35f && ! v.released)
        {
            const float fade = clampf ((v.timeSec - 0.35f) / 0.5f, 0.0f, 1.0f);
            vib = p.vibratoCents * fade * std::sin (kTwoPi * p.vibratoHz * v.timeSec);
        }
        const float scoop = -p.scoopCents * v.scoopEnv;

        const float loud = std::pow (ch.sCc11, 1.6f) * ch.sCc7 * ch.sCc7 * (0.65f + 0.35f * cc1);
        const float levelGain = p.outputGain * v.velAmp * loud;

        float inc[BrassVoice::kMaxUnison];
        for (int u = 0; u < N; ++u)
        {
            v.driftPhase[u] += v.driftRate[u] * (float) n / sr;
            if (v.driftPhase[u] >= 1.0f) v.driftPhase[u] -= 1.0f;
            const float drift = p.driftCents * std::sin (kTwoPi * v.driftPhase[u]);
            const float cents = v.detune[u] + drift + vib + scoop;
            inc[u] = noteHz * std::pow (2.0f, cents / 1200.0f) / sr;
        }

        const float scoopDecay = onePoleCoef (0.028f, sr);
        const float blatDecay = onePoleCoef (0.065f, sr);
        const float drive = p.drive * (1.0f + 1.2f * v.blatEnv) * (0.6f + 0.6f * dyn);
        const float driveNorm = 1.0f / std::tanh (drive);
        const float dcCoef = 1.0f - 2.0f * kPi * 20.0f / sr;

        for (int i = 0; i < n; ++i)
        {
            // envelope
            switch (v.stage)
            {
                case 0:
                    v.env = v.attackTarget + (v.env - v.attackTarget) * v.attackCoef;
                    if (v.env >= 1.0f) { v.env = 1.0f; v.stage = 1; }
                    break;
                case 1:
                    v.env = v.sustainLevel + (v.env - v.sustainLevel) * v.decayCoef;
                    if (std::abs (v.env - v.sustainLevel) < 1e-4f) v.stage = 2;
                    break;
                case 2: break;
                default:
                    v.env *= v.releaseCoef;
                    if (v.env < 1e-4f) { v.active = false; return; }
                    break;
            }

            // unison oscillators
            float sumL = 0, sumR = 0;
            for (int u = 0; u < N; ++u)
            {
                float ph = v.phase[u];
                const float dt = inc[u];
                float saw = 2.0f * ph - 1.0f - polyBlep (ph, dt);
                float ph2 = ph + (1.0f - p.pulseWidth);
                if (ph2 >= 1.0f) ph2 -= 1.0f;
                float pulse = (ph < p.pulseWidth ? 1.0f : -1.0f) + polyBlep (ph, dt) - polyBlep (ph2, dt);
                float s = p.sawLevel * saw + p.pulseLevel * pulse;
                ph += dt;
                if (ph >= 1.0f) ph -= 1.0f;
                v.phase[u] = ph;
                sumL += s * v.gainL[u];
                sumR += s * v.gainR[u];
            }

            // breath + blat noise
            const float noise = rng.next();
            const float breath = v.breathBp.bp (noise) * p.breath * (0.4f + v.env) * (0.5f + 0.5f * v.vel01);
            const float blat = v.blatBp.bp (rng.next()) * p.blatNoise * v.blatEnv * v.blatEnv * 2.0f;

            float out[2] = { sumL + breath + blat, sumR + breath - blat * 0.5f };
            for (int s = 0; s < 2; ++s)
            {
                float x = v.lp1[s].lp (out[s]);
                x = v.lp2[s].lp (x);
                const float form = p.formantGain1 * v.f1[s].bp (x) + p.formantGain2 * v.f2[s].bp (x);
                x = x + form;
                x = std::tanh (drive * x) * driveNorm;
                out[s] = x;
            }

            // DC blocker (asymmetric pulse + saturation)
            const float yl = out[0] - v.dcInL + dcCoef * v.dcL; v.dcInL = out[0]; v.dcL = yl;
            const float yr = out[1] - v.dcInR + dcCoef * v.dcR; v.dcInR = out[1]; v.dcR = yr;

            const float g = v.env * levelGain;
            L[i] += yl * g;
            R[i] += yr * g;

            v.scoopEnv *= scoopDecay;
            v.blatEnv *= blatDecay;
        }
        v.timeSec += (float) n / sr;
    }

    const BrassPreset* pre = &kBrass[0];
    float sr = 48000.0f;
    uint32_t rngSeed = 1;
    Rng rng;
    ChannelState ch;
    InstrumentParams params;
    BrassVoice voices[kVoices];
    uint64_t ageCounter = 0;
};

// ===========================================================================
// TIMPANI - modal membrane synthesis
// ===========================================================================
class TimpaniSection
{
public:
    static constexpr int kModes = 7;
    static constexpr int kDrums = 4;

    void prepare (float sampleRate, uint32_t seed)
    {
        sr = sampleRate;
        rngSeed = seed;
        reset();
    }

    void reset()
    {
        for (auto& d : drums) d = Drum();
        rng.seed (rngSeed);
        ch = ChannelState();
        ch.cc11 = ch.sCc11 = 1.0f;
        counter = 0;
    }

    void setParams (const InstrumentParams& p) { params = p; }
    ChannelState& channel() { return ch; }

    void noteOn (int note, int velocity)
    {
        Drum* d = nullptr;
        for (auto& x : drums) if (x.note == note) { d = &x; break; }
        if (! d)
        {
            uint64_t best = UINT64_MAX;
            for (auto& x : drums) if (x.lastUsed < best) { best = x.lastUsed; d = &x; }
            *d = Drum();
            d->note = note;
            d->baseHz = midiToHz ((float) note);
            d->pan = clampf ((float) (note - 41) / 25.0f, -0.25f, 0.25f);
        }
        d->lastUsed = ++counter;

        const float v01 = velocity / 127.0f;
        const float atkMul = std::pow (2.0f, (params.attack - 0.5f) * 1.5f);
        const float malletMs = (2.6f - 1.5f * v01) * atkMul;     // harder hit = shorter contact = brighter
        d->pulseLen = std::max (8, (int) (malletMs * 0.001f * sr));
        d->pulsePos = 0;
        const float amp = std::pow (v01, 1.5f);
        d->pulseAmp = amp / ((float) d->pulseLen * 0.6366f);

        // mallet transient noise
        d->noiseEnv = std::max (d->noiseEnv, amp);
        const float brightMul = std::pow (2.0f, (params.brightness - 0.5f) * 1.6f);
        d->noiseLpCoef = 1.0f - std::exp (-kTwoPi * clampf ((900.0f + 4200.0f * v01) * brightMul, 200.0f, 16000.0f) / sr);

        // hard hits stretch the membrane: brief sharp pitch that glides down
        if (velocity > 70)
        {
            const float glide = 0.5f * std::pow ((velocity - 70) / 57.0f, 1.5f);
            d->pitchOffset = std::max (d->pitchOffset, glide);
        }
        d->active = true;
    }

    void allNotesOff()
    {
        // damp drums quickly (muffle)
        for (auto& d : drums) d.damp = true;
    }

    void render (float* L, float* R, int n)
    {
        static const float ratio[kModes] = { 1.0f, 1.5f, 1.99f, 2.44f, 2.98f, 3.53f, 0.62f };
        static const float modeAmp[kModes] = { 1.0f, 0.62f, 0.46f, 0.30f, 0.21f, 0.12f, 0.55f };
        static const float modeT60[kModes] = { 2.6f, 1.8f, 1.45f, 1.1f, 0.85f, 0.6f, 0.28f };

        const float relMul = std::pow (2.0f, (params.release - 0.5f) * 2.0f);
        const float brightMul = std::pow (2.0f, (params.brightness - 0.5f) * 1.6f);
        const float glideDecay = onePoleCoef (0.13f, sr);
        const float noiseDecay = onePoleCoef (0.007f, sr);
        const float ccSmooth = 1.0f - onePoleCoef (0.012f, sr);
        const float dampMul = onePoleCoef (0.08f, sr);
        const float dcCoef = 1.0f - kTwoPi * 18.0f / sr;

        for (int i0 = 0; i0 < n; i0 += kCtrl)
        {
            const int len = std::min (kCtrl, n - i0);
            for (int k = 0; k < len; ++k)
            {
                ch.sCc7 += (ch.cc7 - ch.sCc7) * ccSmooth;
                ch.sCc11 += (ch.cc11 - ch.sCc11) * ccSmooth;
            }
            const float loud = std::pow (ch.sCc11, 1.6f) * ch.sCc7 * ch.sCc7 * 0.62f;

            for (auto& d : drums)
            {
                if (! d.active) continue;

                // update modal coefficients (pitch glide) at control rate
                const float pitchMul = std::pow (2.0f, d.pitchOffset / 12.0f);
                float cr[kModes], ci[kModes];
                for (int m = 0; m < kModes; ++m)
                {
                    const float f = d.baseHz * ratio[m] * pitchMul;
                    const float w = kTwoPi * std::min (f, 0.45f * sr) / sr;
                    float t60 = modeT60[m] * relMul;
                    float r = std::exp (-6.9078f / (t60 * sr));
                    if (d.damp) r *= dampMul;
                    cr[m] = r * std::cos (w);
                    ci[m] = r * std::sin (w);
                }
                const float gL = std::cos ((d.pan + 1.0f) * 0.25f * kPi) * 1.4142f;
                const float gR = std::sin ((d.pan + 1.0f) * 0.25f * kPi) * 1.4142f;

                float energy = 0.0f;
                for (int i = i0; i < i0 + len; ++i)
                {
                    float x = 0.0f;
                    if (d.pulsePos < d.pulseLen)
                    {
                        x = d.pulseAmp * std::sin (kPi * (float) d.pulsePos / (float) d.pulseLen);
                        ++d.pulsePos;
                    }
                    float y = 0.0f;
                    for (int m = 0; m < kModes; ++m)
                    {
                        const float re = d.re[m] * cr[m] - d.im[m] * ci[m] + x;
                        const float im = d.re[m] * ci[m] + d.im[m] * cr[m];
                        d.re[m] = re; d.im[m] = im;
                        y += modeAmp[m] * im;
                    }
                    // mallet felt/stick noise transient
                    const float nz = rng.next();
                    d.noiseLp += (nz - d.noiseLp) * d.noiseLpCoef;
                    y += d.noiseLp * d.noiseEnv * 0.35f * brightMul;
                    d.noiseEnv *= noiseDecay;

                    y *= loud * 0.55f;
                    // DC blocker (strong single-sided mallet pulses)
                    const float yb = y - d.dcIn + dcCoef * d.dcOut;
                    d.dcIn = y; d.dcOut = yb; y = yb;
                    L[i] += y * gL;
                    R[i] += y * gR;
                    energy += std::abs (y);
                    d.pitchOffset *= glideDecay;
                }
                if (energy < 1e-7f && d.pulsePos >= d.pulseLen && d.noiseEnv < 1e-5f)
                {
                    d.active = false;
                    std::fill (std::begin (d.re), std::end (d.re), 0.0f);
                    std::fill (std::begin (d.im), std::end (d.im), 0.0f);
                }
            }
        }
    }

private:
    static constexpr int kCtrl = 16;

    struct Drum
    {
        int note = -1;
        float baseHz = 73.4f;
        float pan = 0;
        bool active = false, damp = false;
        uint64_t lastUsed = 0;
        float re[kModes] {}, im[kModes] {};
        int pulseLen = 0, pulsePos = 0;
        float pulseAmp = 0;
        float noiseEnv = 0, noiseLp = 0, noiseLpCoef = 0.5f;
        float pitchOffset = 0;
        float dcIn = 0, dcOut = 0;
    };

    float sr = 48000.0f;
    uint32_t rngSeed = 7;
    Rng rng;
    ChannelState ch;
    InstrumentParams params;
    Drum drums[kDrums];
    uint64_t counter = 0;
};

// ===========================================================================
// Concert hall reverb: early reflections + input diffusion + 8-line FDN
// ===========================================================================
class DelayLine
{
public:
    void allocate (int maxSamples)
    {
        int size = 1;
        while (size < maxSamples + 4) size <<= 1;
        buf.assign ((size_t) size, 0.0f);
        mask = size - 1;
        w = 0;
    }
    void clear() { std::fill (buf.begin(), buf.end(), 0.0f); w = 0; }
    inline void push (float x) { buf[(size_t) w] = x; w = (w + 1) & mask; }
    inline float tap (int delay) const { return buf[(size_t) ((w - 1 - delay) & mask)]; }
    inline float tapFrac (float delay) const
    {
        const int d = (int) delay;
        const float f = delay - (float) d;
        return tap (d) * (1.0f - f) + tap (d + 1) * f;
    }

private:
    std::vector<float> buf;
    int mask = 0, w = 0;
};

class Allpass
{
public:
    void prepare (int len) { d.allocate (len); length = len; }
    void clear() { d.clear(); }
    inline float process (float x, float g)
    {
        const float delayed = d.tap (length - 1);
        const float v = x + g * delayed;
        d.push (v);
        return delayed - g * v;
    }

private:
    DelayLine d;
    int length = 1;
};

class HallReverb
{
public:
    static constexpr int kLines = 8;

    void prepare (float sampleRate)
    {
        sr = sampleRate;
        const float maxScale = 1.6f;
        for (int i = 0; i < kLines; ++i)
            lines[i].allocate ((int) (kLineMs[i] * maxScale * 0.001f * sr) + (int) (0.004f * sr));
        preDelay.allocate ((int) (0.1f * sr));
        const float apMs[4] = { 4.77f, 3.59f, 12.73f, 9.30f };
        for (int c = 0; c < 2; ++c)
            for (int k = 0; k < 4; ++k)
                ap[c][k].prepare (std::max (1, (int) (apMs[k] * (c ? 1.07f : 1.0f) * 0.001f * sr)));
        setSize (0.7f);
        clear();
    }

    void clear()
    {
        for (auto& l : lines) l.clear();
        preDelay.clear();
        for (auto& c : ap) for (auto& a : c) a.clear();
        std::fill (std::begin (damp), std::end (damp), 0.0f);
        hpL = hpR = hpInL = hpInR = 0;
        modPhase = 0;
    }

    void setSize (float size)
    {
        size = clampf (size, 0.0f, 1.0f);
        if (std::abs (size - currentSize) < 1e-5f) return;
        currentSize = size;
        const float scale = 0.55f + size * 1.0f;
        const float rt60 = 0.9f + size * 4.6f;
        for (int i = 0; i < kLines; ++i)
        {
            lineLen[i] = kLineMs[i] * scale * 0.001f * sr;
            fbGain[i] = std::pow (10.0f, -3.0f * lineLen[i] / (rt60 * sr));
        }
        const float dampHz = 9500.0f - size * 4500.0f;
        dampCoef = std::exp (-kTwoPi * dampHz / sr);
        preDelaySamples = (int) ((0.008f + size * 0.032f) * sr);
        for (int k = 0; k < 6; ++k)
        {
            erL[k] = (int) (kErL[k] * scale * 0.001f * sr);
            erR[k] = (int) (kErR[k] * scale * 0.001f * sr);
        }
    }

    // in: send bus; out: wet signal (overwrites)
    void process (const float* inL, const float* inR, float* outL, float* outR, int n)
    {
        const float hpCoef = 1.0f - kTwoPi * 70.0f / sr;
        const float modInc = 0.31f / sr;
        const float modDepth = 0.0007f * sr;
        for (int i = 0; i < n; ++i)
        {
            preDelay.push (0.5f * (inL[i] + inR[i]));
            const float pdl = preDelay.tap (preDelaySamples);
            // stereo input taken partly from each side to keep the seating image in the tail
            const float xl = 0.6f * inL[i] + 0.4f * pdl;
            const float xr = 0.6f * inR[i] + 0.4f * pdl;

            // early reflections from the pre-delayed mono feed
            float el = 0, er = 0;
            for (int k = 0; k < 6; ++k)
            {
                el += kErGain[k] * preDelay.tap (preDelaySamples + erL[k]);
                er += kErGain[k] * preDelay.tap (preDelaySamples + erR[k]);
            }

            float dl = xl, dr = xr;
            for (int k = 0; k < 4; ++k)
            {
                dl = ap[0][k].process (dl, 0.62f);
                dr = ap[1][k].process (dr, 0.62f);
            }

            // FDN read with slow modulation on two lines (kills metallic ringing)
            modPhase += modInc;
            if (modPhase >= 1.0f) modPhase -= 1.0f;
            const float m1 = modDepth * (1.0f + std::sin (kTwoPi * modPhase));
            const float m2 = modDepth * (1.0f + std::cos (kTwoPi * modPhase * 1.37f));
            float s[kLines];
            for (int j = 0; j < kLines; ++j)
            {
                float len = lineLen[j];
                if (j == 1) len += m1;
                if (j == 6) len += m2;
                float v = lines[j].tapFrac (len);
                damp[j] = v * (1.0f - dampCoef) + damp[j] * dampCoef;
                s[j] = damp[j] * fbGain[j];
            }
            const float wetL = s[0] + s[2] + s[4] + s[6];
            const float wetR = s[1] + s[3] + s[5] + s[7];

            hadamard8 (s);
            for (int j = 0; j < kLines; ++j)
                lines[j].push (s[j] + ((j & 1) ? dr : dl) * 0.5f);

            float ol = 0.42f * wetL + 0.55f * el;
            float orr = 0.42f * wetR + 0.55f * er;
            // low cut on the wet signal
            const float yl = ol - hpInL + hpCoef * hpL; hpInL = ol; hpL = yl;
            const float yr = orr - hpInR + hpCoef * hpR; hpInR = orr; hpR = yr;
            outL[i] = yl;
            outR[i] = yr;
        }
    }

private:
    static void hadamard8 (float* s)
    {
        for (int h = 1; h < kLines; h <<= 1)
            for (int i = 0; i < kLines; i += h << 1)
                for (int j = i; j < i + h; ++j)
                {
                    const float a = s[j], b = s[j + h];
                    s[j] = a + b;
                    s[j + h] = a - b;
                }
        const float norm = 0.35355339f; // 1/sqrt(8)
        for (int i = 0; i < kLines; ++i) s[i] *= norm;
    }

    static constexpr float kLineMs[kLines] = { 29.7f, 37.1f, 41.1f, 43.7f, 53.3f, 59.9f, 67.7f, 73.3f };
    static constexpr float kErL[6] = { 7.1f, 13.3f, 19.7f, 27.1f, 37.3f, 45.9f };
    static constexpr float kErR[6] = { 9.3f, 15.1f, 22.9f, 29.3f, 39.1f, 48.7f };
    static constexpr float kErGain[6] = { 0.42f, 0.36f, 0.30f, 0.25f, 0.20f, 0.16f };

    float sr = 48000.0f;
    DelayLine lines[kLines];
    DelayLine preDelay;
    Allpass ap[2][4];
    float lineLen[kLines] {}, fbGain[kLines] {}, damp[kLines] {};
    float dampCoef = 0.5f;
    int preDelaySamples = 0;
    int erL[6] {}, erR[6] {};
    float currentSize = -1.0f;
    float hpL = 0, hpR = 0, hpInL = 0, hpInR = 0;
    float modPhase = 0;
};

constexpr float HallReverb::kLineMs[];
constexpr float HallReverb::kErL[];
constexpr float HallReverb::kErR[];
constexpr float HallReverb::kErGain[];

// ===========================================================================
// Master look-ahead peak limiter (-1 dBFS ceiling)
// ===========================================================================
class Limiter
{
public:
    void prepare (float sampleRate)
    {
        sr = sampleRate;
        look = std::max (8, (int) (0.0015f * sr));
        dl.allocate (look + 2);
        dr.allocate (look + 2);
        reqHist.assign ((size_t) look + 1, 1.0f);
        box.assign ((size_t) look, 1.0f);
        releaseCoef = onePoleCoef (0.12f, sr);
        clear();
    }
    void clear()
    {
        dl.clear(); dr.clear();
        std::fill (reqHist.begin(), reqHist.end(), 1.0f);
        std::fill (box.begin(), box.end(), 1.0f);
        boxSum = (float) look;
        hIdx = bIdx = 0;
        gain = 1.0f;
    }
    int latency() const { return look; }

    void process (float* L, float* R, int n)
    {
        for (int i = 0; i < n; ++i)
        {
            const float peak = std::max (std::abs (L[i]), std::abs (R[i]));
            const float req = peak > ceiling ? ceiling / peak : 1.0f;
            reqHist[(size_t) hIdx] = req;
            hIdx = (hIdx + 1) % (int) reqHist.size();
            float held = 1.0f;
            for (float v : reqHist) held = std::min (held, v);

            boxSum += held - box[(size_t) bIdx];
            box[(size_t) bIdx] = held;
            bIdx = (bIdx + 1) % look;
            const float smoothed = boxSum / (float) look;

            gain = smoothed < gain ? smoothed : smoothed + (gain - smoothed) * releaseCoef;

            dl.push (L[i]);
            dr.push (R[i]);
            const float ol = dl.tap (look - 1) * gain;
            const float orr = dr.tap (look - 1) * gain;
            if (bypass) { L[i] = dl.tap (look - 1); R[i] = dr.tap (look - 1); continue; }
            L[i] = clampf (ol, -ceiling, ceiling);
            R[i] = clampf (orr, -ceiling, ceiling);
        }
    }

private:
    float sr = 48000.0f;
    int look = 64;
    const float ceiling = 0.891f; // -1 dBFS
    DelayLine dl, dr;
    std::vector<float> reqHist, box;
    float boxSum = 0;
    int hIdx = 0, bIdx = 0;
    float gain = 1.0f, releaseCoef = 0.99f;
public:
    bool bypass = false;
};

// Orchestral seating
struct Seat { float defaultPan; float reverbSend; float rearDelayMs; float rearLowpassHz; };
const Seat kSeats[NumInstruments] = {
    { -0.35f, 0.55f, 0.0f, 0.0f },     // horns: left-centre, bells face the back wall
    {  0.50f, 0.34f, 0.0f, 0.0f },     // trumpets: right
    {  0.22f, 0.34f, 0.0f, 0.0f },     // trombones: centre-right
    {  0.32f, 0.30f, 0.0f, 0.0f },     // tuba: centre-right
    {  0.00f, 0.62f, 7.0f, 8500.0f },  // timpani: centre-rear (later, darker, wetter)
};

} // namespace

// ===========================================================================
const char* instrumentName (int i)
{
    static const char* names[] = { "Horn Ensemble", "Trumpets", "Trombones", "Tuba", "Timpani" };
    return (i >= 0 && i < NumInstruments) ? names[i] : "";
}

const char* instrumentId (int i)
{
    static const char* ids[] = { "horns", "trumpets", "trombones", "tuba", "timpani" };
    return (i >= 0 && i < NumInstruments) ? ids[i] : "";
}

const std::vector<Preset>& factoryPresets()
{
    static const std::vector<Preset> presets = [] {
        std::vector<Preset> v;
        auto seated = [] (float bright, float atk, float rel) {
            std::array<InstrumentParams, NumInstruments> a {};
            for (int i = 0; i < NumInstruments; ++i)
            {
                a[(size_t) i].levelDb = 0.0f;
                a[(size_t) i].pan = kSeats[i].defaultPan;
                a[(size_t) i].brightness = bright;
                a[(size_t) i].attack = atk;
                a[(size_t) i].release = rel;
            }
            return a;
        };

        Preset full { "Conan-Style Full Orchestra", seated (0.5f, 0.5f, 0.5f), { 0.72f, 0.30f, -2.0f } };
        full.inst[Trumpets].levelDb = -1.0f;
        full.inst[Timpani].levelDb = 0.5f;
        v.push_back (full);

        Preset dry { "Dry Studio", seated (0.58f, 0.45f, 0.4f), { 0.22f, 0.08f, -0.5f } };
        for (auto& p : dry.inst) p.pan *= 0.8f;
        dry.inst[Timpani].release = 0.42f;
        v.push_back (dry);

        Preset cav { "Cavern Hall", seated (0.40f, 0.6f, 0.68f), { 1.0f, 0.52f, -1.0f } };
        for (auto& p : cav.inst) p.pan *= 1.15f;
        cav.inst[Timpani].release = 0.75f;
        cav.inst[Timpani].levelDb = 1.5f;
        cav.inst[Trumpets].levelDb = -2.0f;
        v.push_back (cav);
        return v;
    }();
    return presets;
}

// ===========================================================================
struct OrchestraEngine::Impl
{
    float sr = 48000.0f;
    int maxBlock = 512;
    BrassSection brass[4];
    TimpaniSection timp;
    HallReverb reverb;
    Limiter limiter;
    InstrumentParams inst[NumInstruments];
    GlobalParams global;
    uint32_t mask = 0xFFFFFFFFu;

    std::vector<float> secL, secR, sendL, sendR, wetL, wetR;
    DelayLine rearL, rearR;
    float rearLpL = 0, rearLpR = 0;
    float smoothedLevel[NumInstruments] {};
    float smoothedPanL[NumInstruments] {}, smoothedPanR[NumInstruments] {};
    float smoothedMaster = 1.0f, smoothedDry = 1.0f, smoothedWet = 0.0f;
    bool firstBlock = true;
};

OrchestraEngine::OrchestraEngine() : impl (std::make_unique<Impl>())
{
    const auto& p = factoryPresets().front();
    for (int i = 0; i < NumInstruments; ++i) impl->inst[i] = p.inst[(size_t) i];
    impl->global = p.global;
}

OrchestraEngine::~OrchestraEngine() = default;

void OrchestraEngine::prepare (double sampleRate, int maxBlockSize)
{
    auto& m = *impl;
    m.sr = (float) sampleRate;
    m.maxBlock = std::max (16, maxBlockSize);
    for (int i = 0; i < 4; ++i) m.brass[i].prepare (i, m.sr, 0xB4A55000u + (uint32_t) i * 7919u);
    m.timp.prepare (m.sr, 0x71A9A11u);
    m.reverb.prepare (m.sr);
    m.limiter.prepare (m.sr);
    const size_t n = (size_t) m.maxBlock;
    m.secL.assign (n, 0); m.secR.assign (n, 0);
    m.sendL.assign (n, 0); m.sendR.assign (n, 0);
    m.wetL.assign (n, 0); m.wetR.assign (n, 0);
    m.rearL.allocate ((int) (0.02f * m.sr));
    m.rearR.allocate ((int) (0.02f * m.sr));
    reset();
}

void OrchestraEngine::reset()
{
    auto& m = *impl;
    for (int i = 0; i < 4; ++i) { m.brass[i].reset(); m.brass[i].setParams (m.inst[i]); }
    m.timp.reset();
    m.timp.setParams (m.inst[Timpani]);
    m.reverb.clear();
    m.limiter.clear();
    m.rearL.clear(); m.rearR.clear();
    m.rearLpL = m.rearLpR = 0;
    m.firstBlock = true;
}

void OrchestraEngine::setInstrumentParams (int index, const InstrumentParams& p)
{
    if (index < 0 || index >= NumInstruments) return;
    impl->inst[index] = p;
    if (index < 4) impl->brass[index].setParams (p);
    else impl->timp.setParams (p);
}

void OrchestraEngine::setGlobalParams (const GlobalParams& p) { impl->global = p; }
void OrchestraEngine::setInstrumentMask (uint32_t mask) { impl->mask = mask; }
int OrchestraEngine::getLatencySamples() const { return impl->limiter.latency(); }
void OrchestraEngine::setLimiterBypassed (bool b) { impl->limiter.bypass = b; }

void OrchestraEngine::handleMidi (uint8_t status, uint8_t d1, uint8_t d2)
{
    auto& m = *impl;
    const int type = status & 0xF0;
    const int chn = status & 0x0F;
    if (chn >= NumInstruments) return; // channels 6-16 are not used

    ChannelState& cs = chn < 4 ? m.brass[chn].channel() : m.timp.channel();

    if (type == 0x90 && d2 > 0)
    {
        if (chn < 4) m.brass[chn].noteOn (d1, d2);
        else m.timp.noteOn (d1, d2);
    }
    else if (type == 0x80 || (type == 0x90 && d2 == 0))
    {
        if (chn < 4) m.brass[chn].noteOff (d1);
        // timpani ring freely; note-offs are ignored
    }
    else if (type == 0xB0)
    {
        const float v = d2 / 127.0f;
        switch (d1)
        {
            case 1: cs.cc1 = v; break;
            case 7: cs.cc7 = v; break;
            case 11: cs.cc11 = v; break;
            case 121: cs.resetControllers(); break;
            case 120:
            case 123:
                if (chn < 4) m.brass[chn].allNotesOff();
                else m.timp.allNotesOff();
                break;
            default: break;
        }
    }
}

void OrchestraEngine::process (float* left, float* right, int numSamples, const MidiEvent* events, int numEvents)
{
    int pos = 0, e = 0;
    while (pos < numSamples)
    {
        while (e < numEvents && events[e].sampleOffset <= pos)
        {
            handleMidi (events[e].status, events[e].data1, events[e].data2);
            ++e;
        }
        int next = numSamples;
        if (e < numEvents) next = std::min (next, std::max (pos + 1, events[e].sampleOffset));
        next = std::min (next, pos + impl->maxBlock);
        renderChunk (left, right, pos, next - pos);
        pos = next;
    }
    while (e < numEvents) { handleMidi (events[e].status, events[e].data1, events[e].data2); ++e; }
}

void OrchestraEngine::renderChunk (float* left, float* right, int start, int n)
{
    auto& m = *impl;
    float* L = left + start;
    float* R = right + start;
    std::fill (L, L + n, 0.0f);
    std::fill (R, R + n, 0.0f);
    std::fill (m.sendL.begin(), m.sendL.begin() + n, 0.0f);
    std::fill (m.sendR.begin(), m.sendR.begin() + n, 0.0f);

    m.reverb.setSize (m.global.reverbSize);
    const float smoothK = 1.0f - onePoleCoef (0.02f, m.sr);

    for (int s = 0; s < NumInstruments; ++s)
    {
        std::fill (m.secL.begin(), m.secL.begin() + n, 0.0f);
        std::fill (m.secR.begin(), m.secR.begin() + n, 0.0f);
        if (s < 4) m.brass[s].render (m.secL.data(), m.secR.data(), n);
        else m.timp.render (m.secL.data(), m.secR.data(), n);

        const bool audible = (m.mask >> s) & 1u;
        const float targetLevel = audible ? dbToGain (m.inst[s].levelDb) : 0.0f;
        const float pan = clampf (m.inst[s].pan, -1.0f, 1.0f);
        const float a = (pan + 1.0f) * 0.25f * kPi;
        const float tPanL = std::min (1.0f, 1.4142f * std::cos (a));
        const float tPanR = std::min (1.0f, 1.4142f * std::sin (a));
        if (m.firstBlock)
        {
            m.smoothedLevel[s] = targetLevel;
            m.smoothedPanL[s] = tPanL;
            m.smoothedPanR[s] = tPanR;
        }

        const bool rear = kSeats[s].rearDelayMs > 0.0f;
        const int rearDelay = (int) (kSeats[s].rearDelayMs * 0.001f * m.sr);
        const float rearLp = rear ? 1.0f - std::exp (-kTwoPi * kSeats[s].rearLowpassHz / m.sr) : 1.0f;
        const float send = kSeats[s].reverbSend;

        for (int i = 0; i < n; ++i)
        {
            m.smoothedLevel[s] += (targetLevel - m.smoothedLevel[s]) * smoothK;
            m.smoothedPanL[s] += (tPanL - m.smoothedPanL[s]) * smoothK;
            m.smoothedPanR[s] += (tPanR - m.smoothedPanR[s]) * smoothK;
            float xl = m.secL[(size_t) i];
            float xr = m.secR[(size_t) i];
            // balance-style pan on the stereo section image
            const float bl = m.smoothedPanL[s], br = m.smoothedPanR[s];
            float ol = xl * bl + xr * (1.0f - br) * 0.5f;
            float orr = xr * br + xl * (1.0f - bl) * 0.5f;
            ol *= m.smoothedLevel[s];
            orr *= m.smoothedLevel[s];
            if (rear)
            {
                m.rearL.push (ol); m.rearR.push (orr);
                m.rearLpL += (m.rearL.tap (rearDelay) - m.rearLpL) * rearLp;
                m.rearLpR += (m.rearR.tap (rearDelay) - m.rearLpR) * rearLp;
                L[i] += m.rearLpL * 0.86f;
                R[i] += m.rearLpR * 0.86f;
            }
            else
            {
                L[i] += ol;
                R[i] += orr;
            }
            m.sendL[(size_t) i] += ol * send;
            m.sendR[(size_t) i] += orr * send;
        }
    }

    m.reverb.process (m.sendL.data(), m.sendR.data(), m.wetL.data(), m.wetR.data(), n);

    const float mix = clampf (m.global.reverbMix, 0.0f, 1.0f);
    const float tDry = std::min (1.0f, 2.0f * (1.0f - mix));
    const float tWet = std::min (1.0f, 2.0f * mix) * 1.8f;
    const float tMaster = dbToGain (m.global.masterDb);
    if (m.firstBlock) { m.smoothedDry = tDry; m.smoothedWet = tWet; m.smoothedMaster = tMaster; m.firstBlock = false; }
    for (int i = 0; i < n; ++i)
    {
        m.smoothedDry += (tDry - m.smoothedDry) * smoothK;
        m.smoothedWet += (tWet - m.smoothedWet) * smoothK;
        m.smoothedMaster += (tMaster - m.smoothedMaster) * smoothK;
        L[i] = (L[i] * m.smoothedDry + m.wetL[(size_t) i] * m.smoothedWet) * m.smoothedMaster;
        R[i] = (R[i] * m.smoothedDry + m.wetR[(size_t) i] * m.smoothedWet) * m.smoothedMaster;
    }
    m.limiter.process (L, R, n);
}

} // namespace bard
