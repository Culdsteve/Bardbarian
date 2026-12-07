// Bardbarian - hybrid orchestral synthesis engine
// Everything here is synthesized from oscillators, filters, resonators and noise: no samples.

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
// HYBRID VOICE SECTIONS: virtual-analog unison -> resonant filters -> formant bank
// (brass, strings, woodwinds, choir)
// ===========================================================================
struct HybridPreset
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
    // choir / formant extensions
    float dryLevel;         // level of the filtered source next to the formant bank
    bool vowelMode;         // formants follow the vowel table (CC20) instead of fixed values
    float formantGain3;     // third formant (vowel mode)
    float consonantHz;      // band of the consonant noise burst (vowel mode)
};

// Horns: dark, round.  Trumpets: bright, edgy.  Trombones: buzzy.  Tuba: deep, soft-edged.
// Strings: wide unison, bow noise.  Choir: vowel formants + consonant bark.  Oboe: nasal reed.  Flute: airy.
const HybridPreset kHybrid[] = {
    // unison det  drift saw   pulse  pw    harm  envOct res    f1     f2      fQ    fg1   fg2   breath  bFreq   att    dec    sus    rel    scoop blat  bOct vib  vHz  drive spread gain   dry  vowel fg3  consHz
    {  5,    16.f, 4.f, 0.85f, 0.25f, 0.42f, 3.2f, 1.6f, 0.75f, 400.f, 1000.f, 2.2f, 1.1f, 0.5f, 0.040f, 1800.f, 95.f,  260.f, 0.86f, 260.f, 90.f, 0.25f, 1.0f, 5.f, 4.9f, 1.3f, 0.55f, 0.80f, 1.0f, false, 0.f, 0.f },   // horns
    {  3,    10.f, 3.f, 0.70f, 0.55f, 0.30f, 7.5f, 2.0f, 0.95f, 1250.f, 2700.f, 2.6f, 1.0f, 1.0f, 0.030f, 3600.f, 40.f,  180.f, 0.80f, 150.f, 70.f, 0.45f, 1.4f, 7.f, 5.6f, 2.2f, 0.45f, 1.15f, 1.0f, false, 0.f, 0.f },   // trumpets
    {  4,    12.f, 3.f, 0.60f, 0.70f, 0.22f, 5.0f, 1.8f, 1.15f, 520.f, 1350.f, 2.8f, 1.2f, 1.1f, 0.035f, 2400.f, 60.f,  220.f, 0.84f, 190.f, 80.f, 0.55f, 1.3f, 3.f, 5.0f, 3.2f, 0.35f, 0.50f, 1.0f, false, 0.f, 0.f },   // trombones
    {  3,     9.f, 2.f, 0.90f, 0.20f, 0.45f, 2.6f, 1.3f, 0.70f, 230.f, 620.f,  1.8f, 1.2f, 0.4f, 0.030f, 900.f,  80.f,  300.f, 0.88f, 240.f, 60.f, 0.20f, 0.8f, 2.f, 4.5f, 1.2f, 0.20f, 0.78f, 1.0f, false, 0.f, 0.f },   // tuba
    HybridPreset {}, // timpani (modal)
    {  6,    14.f, 5.f, 1.00f, 0.12f, 0.50f, 4.5f, 1.1f, 0.70f, 260.f, 1150.f, 1.6f, 0.7f, 0.4f, 0.022f, 2600.f, 55.f,  260.f, 0.92f, 260.f, 12.f, 0.22f, 0.7f, 6.f, 5.2f, 1.1f, 0.60f, 0.62f, 1.0f, false, 0.f, 0.f },   // low strings
    {  7,    18.f, 5.f, 1.00f, 0.10f, 0.50f, 6.0f, 1.2f, 0.70f, 450.f, 2600.f, 1.6f, 0.6f, 0.5f, 0.020f, 3800.f, 85.f,  300.f, 0.92f, 320.f, 10.f, 0.18f, 0.8f, 9.f, 5.3f, 1.1f, 0.85f, 0.50f, 1.0f, false, 0.f, 0.f },   // high strings
    {  6,    22.f, 6.f, 0.80f, 0.40f, 0.35f, 9.0f, 0.8f, 0.60f, 700.f, 1220.f, 5.0f, 1.0f, 0.6f, 0.050f, 4200.f, 120.f, 400.f, 0.90f, 380.f, 15.f, 0.90f, 0.0f, 16.f, 5.4f, 1.2f, 0.90f, 0.62f, 0.10f, true, 0.35f, 4300.f }, // choir
    {  1,     0.f, 2.f, 0.30f, 0.90f, 0.20f, 6.0f, 1.4f, 1.10f, 1100.f, 2900.f, 2.5f, 1.2f, 0.8f, 0.030f, 2500.f, 45.f,  200.f, 0.85f, 140.f, 25.f, 0.10f, 0.6f, 14.f, 5.2f, 1.6f, 0.00f, 0.55f, 1.0f, false, 0.f, 0.f },   // oboe
    HybridPreset {}, // percussion (modal)
    {  1,     0.f, 2.f, 0.25f, 0.15f, 0.50f, 2.2f, 1.6f, 0.70f, 800.f, 2200.f, 1.5f, 0.3f, 0.2f, 0.120f, 2800.f, 70.f,  200.f, 0.90f, 160.f, 15.f, 0.05f, 0.4f, 10.f, 5.0f, 1.0f, 0.00f, 3.40f, 1.0f, false, 0.f, 0.f },   // flute
};

// Vowel formant table (F1, F2, F3 in Hz, mixed-voice averages): A E I O U
const float kVowels[5][3] = {
    { 700.f, 1220.f, 2600.f },
    { 450.f, 1900.f, 2550.f },
    { 300.f, 2200.f, 2950.f },
    { 460.f,  800.f, 2830.f },
    { 330.f,  700.f, 2530.f },
};

struct ChannelState
{
    float cc1 = 100.0f / 127.0f, cc7 = 100.0f / 127.0f, cc11 = 1.0f;
    float cc2 = 1.0f, cc74 = 0.5f;     // breath (winds), brightness / timbre: neutral at their defaults
    float bend = 0.0f;                 // semitones
    float bendRange = 2.0f;            // RPN 0
    int rpnMsb = 127, rpnLsb = 127;
    int vowel = 0;
    // smoothed
    float sCc1 = cc1, sCc7 = cc7, sCc11 = cc11, sCc2 = cc2, sCc74 = cc74, sBend = 0.0f;
    void resetControllers()
    {
        cc1 = 100.0f / 127.0f; cc7 = 100.0f / 127.0f; cc11 = 1.0f; cc2 = 1.0f; cc74 = 0.5f; bend = 0.0f;
        rpnMsb = rpnLsb = 127; vowel = 0;
    }
};

struct HybridVoice
{
    static constexpr int kMaxUnison = 8;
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

    Svf lp1[2], lp2[2], f1[2], f2[2], f3[2];
    Svf breathBp, blatBp;
    float timeSec = 0;
    float blatEnv = 0, scoopEnv = 0;
    float formant[3] {}, formantTarget[3] {};
    float dcL = 0, dcR = 0, dcInL = 0, dcInR = 0;
    float glideCents = 0;      // legato: pitch moves from the previous note
    bool pluck = false;        // strings with CC1 at zero: pizzicato (plucked, rings past the note-off)
    float pluckCoef = 0, pluckBright = 0;
};

class HybridSection
{
public:
    void prepare (int presetIndex, float sampleRate, uint32_t seed)
    {
        pre = &kHybrid[presetIndex];
        index = presetIndex;
        sr = sampleRate;
        rngSeed = seed;
        reset();
    }

    void reset()
    {
        for (auto& v : voices) v = HybridVoice();
        rng.seed (rngSeed);
        ch = ChannelState();
        ageCounter = 0;
    }

    void setParams (const InstrumentParams& p) { params = p; }
    ChannelState& channel() { return ch; }

    bool legato = false;   // performance mode: overlapping notes slur (no new attack); strings pluck at CC1 zero

    void noteOn (int note, int velocity)
    {
        const bool isStrings = index == LowStrings || index == HighStrings;
        if (legato && ! (isStrings && ch.cc1 < 6.0f / 127.0f))
        {
            HybridVoice* held = nullptr;
            int count = 0;
            for (auto& x : voices)
                if (x.active && ! x.released && ! x.pluck) { held = &x; ++count; }
            if (count == 1 && held->note != note && held->timeSec > 0.03f)
            {
                // slur: the sounding voice moves to the new pitch without a new attack
                held->glideCents += (float) (held->note - note) * 100.0f;
                held->note = note;
                held->age = ++ageCounter;
                held->vel01 = std::max (held->vel01 * 0.85f, velocity / 127.0f);
                if (held->stage == 3) held->stage = 2;
                return;
            }
        }
        HybridVoice* v = nullptr;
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
                if (! v.pluck) v.stage = 3;   // a plucked string rings on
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
        const float bendSmooth = 1.0f - onePoleCoef (0.003f, sr);
        for (int i = 0; i < n; i += kCtrl)
        {
            const int len = std::min (kCtrl, n - i);
            for (int k = 0; k < len; ++k)
            {
                ch.sCc1 += (ch.cc1 - ch.sCc1) * ccSmooth;
                ch.sCc7 += (ch.cc7 - ch.sCc7) * ccSmooth;
                ch.sCc11 += (ch.cc11 - ch.sCc11) * ccSmooth;
                ch.sCc2 += (ch.cc2 - ch.sCc2) * ccSmooth;
                ch.sCc74 += (ch.cc74 - ch.sCc74) * ccSmooth;
                ch.sBend += (ch.bend - ch.sBend) * bendSmooth;
            }
            for (auto& v : voices)
                if (v.active) renderVoice (v, L + i, R + i, len);
        }
    }

private:
    static constexpr int kVoices = 16;
    static constexpr int kCtrl = 16;

    void vowelFormants (int note, int vowel, float* out) const
    {
        const auto& f = kVowels[std::max (0, std::min (4, vowel))];
        // lower voices have slightly lower formants (basses vs sopranos)
        const float reg = std::pow (2.0f, clampf ((float) (note - 60) / 12.0f, -1.5f, 1.5f) * 0.12f);
        for (int k = 0; k < 3; ++k) out[k] = f[k] * reg;
    }

    void startVoice (HybridVoice& v, int note, int velocity)
    {
        const bool retrigger = v.active && v.note == note;
        const float prevEnv = retrigger ? v.env : 0.0f;
        if (! retrigger)
        {
            v = HybridVoice();
            // per-pitch deterministic unison layout: a repeated loop sounds the same every pass
            Rng r;
            r.seed (rngSeed ^ ((uint32_t) note * 2654435761u));
            const int N = std::max (1, pre->unison);
            for (int u = 0; u < N; ++u)
            {
                v.phase[u] = r.uni();
                const float pos = N > 1 ? (float) u / (float) (N - 1) * 2.0f - 1.0f : 0.0f;
                v.detune[u] = pos * 0.5f * pre->detuneCents + r.next() * 1.5f;
                const float pan = clampf (pos * pre->stereoSpread, -1.0f, 1.0f);
                const float a = (pan + 1.0f) * 0.25f * kPi;
                v.gainL[u] = std::cos (a) / std::sqrt ((float) N);
                v.gainR[u] = std::sin (a) / std::sqrt ((float) N);
                v.driftPhase[u] = r.uni();
                v.driftRate[u] = 0.08f + 0.25f * r.uni();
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

        if (pre->vowelMode)
        {
            vowelFormants (note, ch.vowel, v.formantTarget);
            if (! retrigger) for (int k = 0; k < 3; ++k) v.formant[k] = v.formantTarget[k];
        }

        const float atkMul = std::pow (2.0f, (params.attack - 0.5f) * 4.0f);
        const float relMul = std::pow (2.0f, (params.release - 0.5f) * 3.0f);
        float atk = pre->attackMs * atkMul * (v.marcato ? 0.35f : 1.0f) * (1.15f - 0.3f * v.vel01);
        v.attackCoef = onePoleCoef (atk * 0.001f, sr);
        v.attackTarget = v.marcato ? 1.45f : 1.2f;
        v.decayCoef = onePoleCoef ((v.marcato ? 0.6f : 1.0f) * pre->decayMs * 0.001f, sr);
        v.sustainLevel = pre->sustain * (v.marcato ? 0.72f : 1.0f);
        v.releaseCoef = onePoleCoef (pre->releaseMs * relMul * 0.001f, sr);
        v.glideCents = 0.0f;
        v.pluck = legato && (index == LowStrings || index == HighStrings) && ch.cc1 < 6.0f / 127.0f;
        if (v.pluck)
        {
            // pizzicato: near-instant attack, then a free exponential ring (longer for low strings)
            v.attackCoef = onePoleCoef (0.0015f, sr);
            v.attackTarget = 1.3f;
            const float ring = (index == LowStrings ? 1.6f : 0.9f) * relMul * (1.15f - 0.35f * (float) (note - 40) / 50.0f);
            v.pluckCoef = onePoleCoef (std::max (0.08f, ring) / 6.9f, sr);
            v.pluckBright = 1.0f;
            v.env = 0.0f;
        }

        if (v.marcato)
        {
            const float m = (velocity - 110) / 17.0f; // 0..1
            v.blatEnv = 0.6f + 0.4f * m;
            v.scoopEnv = 1.0f;
        }
        else
        {
            v.blatEnv = pre->vowelMode ? 0.35f * v.vel01 : 0.0f;   // choir: soft consonant on every syllable
            v.scoopEnv = 0.18f; // tiny natural scoop on every attack
        }
    }

    void renderVoice (HybridVoice& v, float* L, float* R, int n)
    {
        const HybridPreset& p = *pre;
        const int N = std::max (1, p.unison);
        const float noteHz = midiToHz ((float) v.note);

        // ---------- control-rate computations ----------
        const float cc1 = ch.sCc1;
        const float dyn = clampf (v.env, 0.0f, 1.3f) * (0.35f + 0.65f * v.vel01);
        const float brightOct = (params.brightness - 0.5f) * 2.4f;
        const float cc1Oct = (cc1 - 0.6f) * 2.2f;
        const float blatOct = p.blatCutoffOct * v.blatEnv;
        const float cc74Oct = (ch.sCc74 - 0.5f) * 2.0f;
        float fc = v.pluck ? noteHz * (1.6f + 14.0f * v.pluckBright * v.pluckBright) * std::pow (2.0f, brightOct + cc74Oct)
                           : noteHz * p.baseHarmonic * std::pow (2.0f, brightOct + cc1Oct + cc74Oct + p.envToCutoffOct * (dyn - 0.7f) + blatOct);
        fc = clampf (fc, std::max (90.0f, noteHz * 1.05f), 16000.0f);
        for (int s = 0; s < 2; ++s)
        {
            v.lp1[s].set (fc, p.resonance, sr);
            v.lp2[s].set (fc * 1.35f, 0.6f, sr);
        }
        const float fShift = std::pow (2.0f, (cc1 - 0.6f) * 0.45f + (params.brightness - 0.5f) * 0.3f + 0.15f * v.blatEnv);
        if (p.vowelMode)
        {
            const float glide = 1.0f - onePoleCoef (0.045f, sr / (float) n);
            for (int k = 0; k < 3; ++k) v.formant[k] += (v.formantTarget[k] - v.formant[k]) * glide;
            const float vShift = std::pow (2.0f, (params.brightness - 0.5f) * 0.2f);
            for (int s = 0; s < 2; ++s)
            {
                v.f1[s].set (v.formant[0] * vShift, p.formantQ, sr);
                v.f2[s].set (v.formant[1] * vShift, p.formantQ * 1.3f, sr);
                v.f3[s].set (v.formant[2] * vShift, p.formantQ * 1.6f, sr);
            }
            v.blatBp.set (p.consonantHz, 1.4f, sr);
        }
        else
        {
            for (int s = 0; s < 2; ++s)
            {
                v.f1[s].set (p.formant1 * fShift, p.formantQ, sr);
                v.f2[s].set (p.formant2 * fShift, p.formantQ, sr);
            }
            v.blatBp.set (std::min (noteHz * 5.0f, 5000.0f), 1.8f, sr);
        }
        v.breathBp.set (p.breathFreq * fShift, 1.2f, sr);

        // vibrato (delayed onset) and scoop are evaluated at control rate
        const float vibDepth = p.vibratoCents * params.vibrato * 2.0f;
        float vib = 0.0f;
        if (v.timeSec > 0.3f && ! v.released)
        {
            const float fade = clampf ((v.timeSec - 0.3f) / 0.5f, 0.0f, 1.0f);
            vib = vibDepth * fade * std::sin (kTwoPi * p.vibratoHz * v.timeSec);
        }
        const float scoop = -p.scoopCents * v.scoopEnv;
        const float ensembleMul = std::pow (2.0f, (params.ensemble - 0.5f) * 2.6f);

        const bool wind = index == Flute || index == Oboe;
        float loud = std::pow (ch.sCc11, 1.6f) * ch.sCc7 * ch.sCc7 * (v.pluck ? 1.05f : (0.65f + 0.35f * cc1));
        if (wind) loud *= 0.3f + 0.7f * ch.sCc2;   // CC2 = breath pressure
        const float breathMul = (wind ? 0.35f + 0.9f * ch.sCc2 : 1.0f) * (v.pluck ? 0.05f : 1.0f);
        // legato glide (about 25 ms) and channel pitch bend
        v.glideCents *= onePoleCoef (0.025f, sr / (float) n);
        if (std::abs (v.glideCents) < 0.05f) v.glideCents = 0.0f;
        const float bendCents = ch.sBend * 100.0f + v.glideCents;
        const float levelGain = p.outputGain * v.velAmp * loud;

        float inc[HybridVoice::kMaxUnison];
        for (int u = 0; u < N; ++u)
        {
            v.driftPhase[u] += v.driftRate[u] * (float) n / sr;
            if (v.driftPhase[u] >= 1.0f) v.driftPhase[u] -= 1.0f;
            const float drift = p.driftCents * std::sin (kTwoPi * v.driftPhase[u]);
            const float cents = (v.detune[u] + drift) * ensembleMul + vib + scoop + bendCents;
            inc[u] = std::min (0.45f, noteHz * std::pow (2.0f, cents / 1200.0f) / sr);
        }

        const float toneShift = params.tone - 0.5f;   // -0.5 .. 0.5
        const float sawLevel = p.sawLevel * clampf (1.0f - toneShift * 1.2f, 0.0f, 2.0f);
        const float pulseLevel = p.pulseLevel * clampf (1.0f + toneShift * 1.6f, 0.0f, 2.0f) + std::max (0.0f, toneShift) * 0.3f;

        const float scoopDecay = onePoleCoef (0.028f, sr);
        const float blatDecay = onePoleCoef (p.vowelMode ? 0.022f : 0.065f, sr);
        const float drive = p.drive * std::pow (2.0f, (params.drive - 0.5f) * 2.4f) * (1.0f + 1.2f * v.blatEnv) * (0.6f + 0.6f * dyn);
        const float driveNorm = 1.0f / std::tanh (drive);
        const float dcCoef = 1.0f - 2.0f * kPi * 20.0f / sr;

        for (int i = 0; i < n; ++i)
        {
            // envelope
            switch (v.stage)
            {
                case 0:
                    v.env = v.attackTarget + (v.env - v.attackTarget) * v.attackCoef;
                    if (v.env >= 1.0f) { v.env = 1.0f; v.stage = v.pluck ? 4 : 1; }
                    break;
                case 1:
                    v.env = v.sustainLevel + (v.env - v.sustainLevel) * v.decayCoef;
                    if (std::abs (v.env - v.sustainLevel) < 1e-4f) v.stage = 2;
                    break;
                case 2: break;
                case 4:   // plucked string: free ring
                    v.env *= v.pluckCoef;
                    if (v.env < 1e-4f) { v.active = false; return; }
                    break;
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
                float s = sawLevel * saw + pulseLevel * pulse;
                ph += dt;
                if (ph >= 1.0f) ph -= 1.0f;
                v.phase[u] = ph;
                sumL += s * v.gainL[u];
                sumR += s * v.gainR[u];
            }

            // breath / bow + blat / consonant noise
            const float noise = rng.next();
            const float breath = v.breathBp.bp (noise) * p.breath * breathMul * (0.4f + v.env) * (0.5f + 0.5f * v.vel01);
            const float blat = v.blatBp.bp (rng.next()) * p.blatNoise * v.blatEnv * v.blatEnv * 2.0f;

            float out[2] = { sumL + breath + blat, sumR + breath - blat * 0.5f };
            for (int s = 0; s < 2; ++s)
            {
                float x = v.lp1[s].lp (out[s]);
                x = v.lp2[s].lp (x);
                float form = p.formantGain1 * v.f1[s].bp (x) + p.formantGain2 * v.f2[s].bp (x);
                if (p.vowelMode) form += p.formantGain3 * v.f3[s].bp (x) + blat * 0.8f;
                x = p.dryLevel * x + form;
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
        if (v.pluck) v.pluckBright *= onePoleCoef (0.07f, sr / (float) n);
        v.timeSec += (float) n / sr;
    }

    const HybridPreset* pre = &kHybrid[0];
    int index = 0;
    float sr = 48000.0f;
    uint32_t rngSeed = 1;
    Rng rng;
    ChannelState ch;
    InstrumentParams params;
    HybridVoice voices[kVoices];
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
        const float tune = std::pow (2.0f, (params.tone - 0.5f) * 4.0f / 12.0f);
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
                    const float f = d.baseHz * ratio[m] * pitchMul * tune;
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

// ===========================================================================
// PERCUSSION KIT - modal membranes, bars and plates + shaped noise (channel 10)
// ===========================================================================
struct DrumSpec
{
    int note;
    float f0;
    int modes;
    float ratio[14], amp[14], t60[14];
    float malletMs;     // contact time (longer = softer, darker)
    float noiseLevel, noiseHz, noiseQ;
    int noiseType;      // 0 low-pass, 1 band-pass, 2 high-pass
    float noiseAttackMs, noiseDecayMs;
    float pitchDrop;    // semitones the hit starts sharp (stretched membrane)
    float pan;
    float gain;
    float modeLevel;
};

const DrumSpec kKit[] = {
    // Gran cassa: huge, low, booming membrane
    { perc::GranCassa, 46.f, 6, { 1.0f, 1.59f, 2.14f, 2.30f, 2.65f, 2.92f }, { 1.0f, 0.55f, 0.35f, 0.25f, 0.18f, 0.12f },
      { 1.9f, 1.2f, 0.9f, 0.7f, 0.5f, 0.4f }, 7.0f, 0.55f, 380.f, 0.7f, 0, 0.5f, 60.f, 2.0f, 0.0f, 1.6f, 1.0f },
    // Snare: short body + bright snares
    { perc::Snare, 190.f, 5, { 1.0f, 1.59f, 2.14f, 2.30f, 2.65f }, { 1.0f, 0.6f, 0.4f, 0.3f, 0.2f },
      { 0.22f, 0.16f, 0.12f, 0.10f, 0.08f }, 1.6f, 1.3f, 4200.f, 0.6f, 1, 0.3f, 150.f, 0.6f, 0.08f, 1.25f, 0.7f },
    { perc::SnareAccent, 200.f, 5, { 1.0f, 1.59f, 2.14f, 2.30f, 2.65f }, { 1.0f, 0.6f, 0.4f, 0.3f, 0.2f },
      { 0.25f, 0.18f, 0.13f, 0.10f, 0.08f }, 1.2f, 1.7f, 5200.f, 0.5f, 1, 0.2f, 190.f, 0.9f, 0.08f, 1.0f, 0.8f },
    // Toms / tenor drums
    { perc::TomLow, 78.f, 4, { 1.0f, 1.59f, 2.14f, 2.30f }, { 1.0f, 0.5f, 0.3f, 0.2f }, { 0.9f, 0.6f, 0.4f, 0.3f },
      3.2f, 0.35f, 900.f, 0.8f, 0, 0.3f, 70.f, 1.5f, -0.25f, 1.1f, 1.0f },
    { perc::TomLowMid, 93.f, 4, { 1.0f, 1.59f, 2.14f, 2.30f }, { 1.0f, 0.5f, 0.3f, 0.2f }, { 0.8f, 0.55f, 0.35f, 0.3f },
      3.0f, 0.35f, 1000.f, 0.8f, 0, 0.3f, 65.f, 1.5f, -0.12f, 1.1f, 1.0f },
    { perc::TomMid, 112.f, 4, { 1.0f, 1.59f, 2.14f, 2.30f }, { 1.0f, 0.5f, 0.3f, 0.2f }, { 0.7f, 0.5f, 0.3f, 0.25f },
      2.8f, 0.35f, 1200.f, 0.8f, 0, 0.3f, 60.f, 1.4f, 0.05f, 1.0f, 1.0f },
    { perc::TenorDrum, 128.f, 5, { 1.0f, 1.59f, 2.14f, 2.30f, 2.65f }, { 1.0f, 0.5f, 0.35f, 0.25f, 0.15f }, { 0.45f, 0.3f, 0.22f, 0.18f, 0.14f },
      2.2f, 0.6f, 2400.f, 0.7f, 1, 0.3f, 90.f, 1.0f, 0.15f, 0.95f, 0.9f },
    { perc::TomHigh, 140.f, 4, { 1.0f, 1.59f, 2.14f, 2.30f }, { 1.0f, 0.5f, 0.3f, 0.2f }, { 0.6f, 0.45f, 0.3f, 0.2f },
      2.5f, 0.35f, 1400.f, 0.8f, 0, 0.3f, 55.f, 1.3f, 0.22f, 0.95f, 1.0f },
    // Suspended cymbal: metallic partials + bright wash
    { perc::Cymbal, 410.f, 10, { 1.0f, 1.47f, 2.09f, 2.56f, 3.39f, 4.18f, 5.21f, 6.33f, 7.48f, 8.81f },
      { 0.5f, 0.45f, 0.5f, 0.4f, 0.45f, 0.35f, 0.35f, 0.3f, 0.25f, 0.2f }, { 2.4f, 2.2f, 2.1f, 1.9f, 1.8f, 1.6f, 1.5f, 1.3f, 1.2f, 1.0f },
      0.8f, 1.2f, 6500.f, 0.5f, 2, 2.0f, 1600.f, 0.0f, 0.35f, 0.45f, 0.25f },
    // Tam-tam: dense inharmonic plate, wash blooms after the hit
    { perc::TamTam, 64.f, 14, { 1.0f, 1.41f, 1.83f, 2.27f, 2.79f, 3.31f, 3.92f, 4.47f, 5.13f, 5.88f, 6.61f, 7.44f, 8.37f, 9.2f },
      { 1.0f, 0.8f, 0.7f, 0.65f, 0.6f, 0.55f, 0.5f, 0.45f, 0.4f, 0.35f, 0.3f, 0.28f, 0.25f, 0.2f },
      { 7.0f, 6.5f, 6.0f, 5.6f, 5.2f, 4.8f, 4.4f, 4.0f, 3.6f, 3.3f, 3.0f, 2.8f, 2.6f, 2.4f },
      9.0f, 0.55f, 1500.f, 0.8f, 1, 380.f, 3800.f, 0.0f, -0.2f, 0.9f, 0.6f },
    // Anvils: struck steel bar, partials of a free bar (1, 2.76, 5.40, 8.93)
    { perc::AnvilLow, 880.f, 5, { 1.0f, 2.76f, 5.40f, 8.93f, 1.51f }, { 1.0f, 0.7f, 0.45f, 0.3f, 0.35f },
      { 1.3f, 0.9f, 0.6f, 0.4f, 0.8f }, 0.5f, 0.6f, 7000.f, 0.7f, 2, 0.1f, 25.f, 0.0f, 0.3f, 0.60f, 1.0f },
    { perc::AnvilHigh, 1180.f, 5, { 1.0f, 2.76f, 5.40f, 8.93f, 1.51f }, { 1.0f, 0.7f, 0.45f, 0.3f, 0.35f },
      { 1.2f, 0.8f, 0.55f, 0.35f, 0.7f }, 0.4f, 0.6f, 8000.f, 0.7f, 2, 0.1f, 22.f, 0.0f, 0.3f, 0.58f, 1.0f },
};

const DrumSpec* findDrum (int note)
{
    for (const auto& d : kKit) if (d.note == note) return &d;
    switch (note)   // General-MIDI neighbours
    {
        case 35: return findDrum (perc::GranCassa);
        case 37: case 39: return findDrum (perc::Snare);
        case 50: return findDrum (perc::TomHigh);
        case 51: case 53: case 55: case 57: case 59: return findDrum (perc::Cymbal);
        default: return nullptr;
    }
}

class PercussionSection
{
public:
    static constexpr int kVoices = 16;
    static constexpr int kModes = 14;

    void prepare (float sampleRate, uint32_t seed) { sr = sampleRate; rngSeed = seed; reset(); }

    void reset()
    {
        for (auto& v : voices) v = Voice();
        rng.seed (rngSeed);
        ch = ChannelState();
        counter = 0;
    }

    void setParams (const InstrumentParams& p) { params = p; }
    ChannelState& channel() { return ch; }

    void noteOn (int note, int velocity)
    {
        const DrumSpec* spec = findDrum (note);
        if (! spec) return;
        Voice* v = nullptr;
        for (auto& x : voices) if (x.active && x.spec == spec) { v = &x; break; }   // re-strike the same drum
        if (! v) for (auto& x : voices) if (! x.active) { v = &x; break; }
        if (! v)
        {
            uint64_t best = UINT64_MAX;
            for (auto& x : voices) if (x.lastUsed < best) { best = x.lastUsed; v = &x; }
        }
        if (! v->active || v->spec != spec)
        {
            *v = Voice();
            v->spec = spec;
        }
        v->active = true;
        v->damp = false;
        v->lastUsed = ++counter;

        const float v01 = velocity / 127.0f;
        const float hard = std::pow (2.0f, (params.brightness - 0.5f) * 1.4f);
        const float atkMul = std::pow (2.0f, (params.attack - 0.5f) * 1.5f);
        const float malletMs = spec->malletMs * (1.4f - 0.6f * v01) * atkMul / hard;
        v->pulseLen = std::max (4, (int) (malletMs * 0.001f * sr));
        v->pulsePos = 0;
        const float amp = std::pow (v01, 1.4f);
        v->pulseAmp = amp / ((float) v->pulseLen * 0.6366f);
        v->noisePeak = amp * spec->noiseLevel * (0.6f + 0.4f * hard);
        v->noiseAtk = 1.0f - onePoleCoef (spec->noiseAttackMs * 0.001f, sr);
        v->noiseDec = onePoleCoef (spec->noiseDecayMs * 0.001f * std::pow (2.0f, (params.release - 0.5f) * 1.5f), sr);
        v->noiseEnv = std::max (v->noiseEnv, 0.0f);
        v->noiseTarget = v->noisePeak;
        v->pitchOffset = spec->pitchDrop * v01;
        v->noiseFilter.set (std::min (spec->noiseHz * hard, 0.45f * sr), spec->noiseQ, sr);
    }

    void allNotesOff() { for (auto& v : voices) v.damp = true; }

    void render (float* L, float* R, int n)
    {
        const float relMul = std::pow (2.0f, (params.release - 0.5f) * 2.0f);
        const float tune = std::pow (2.0f, (params.tone - 0.5f) * 4.0f / 12.0f);
        const float glideDecay = onePoleCoef (0.06f, sr);
        const float ccSmooth = 1.0f - onePoleCoef (0.012f, sr);
        const float dampMul = onePoleCoef (0.06f, sr);
        const float dcCoef = 1.0f - kTwoPi * 18.0f / sr;
        const float drive = 0.6f * std::pow (2.0f, (params.drive - 0.5f) * 2.4f);
        const float driveNorm = 1.0f / std::tanh (drive);

        for (int i0 = 0; i0 < n; i0 += kCtrl)
        {
            const int len = std::min (kCtrl, n - i0);
            for (int k = 0; k < len; ++k)
            {
                ch.sCc7 += (ch.cc7 - ch.sCc7) * ccSmooth;
                ch.sCc11 += (ch.cc11 - ch.sCc11) * ccSmooth;
            }
            const float loud = std::pow (ch.sCc11, 1.6f) * ch.sCc7 * ch.sCc7 * 0.6f;

            for (auto& v : voices)
            {
                if (! v.active) continue;
                const DrumSpec& s = *v.spec;
                const float pitchMul = std::pow (2.0f, v.pitchOffset / 12.0f) * tune;
                float cr[kModes], ci[kModes];
                for (int m = 0; m < s.modes; ++m)
                {
                    const float f = s.f0 * s.ratio[m] * pitchMul;
                    const float w = kTwoPi * std::min (f, 0.45f * sr) / sr;
                    float r = std::exp (-6.9078f / (s.t60[m] * relMul * sr));
                    if (v.damp) r *= dampMul;
                    cr[m] = r * std::cos (w);
                    ci[m] = r * std::sin (w);
                }
                const float a = (clampf (s.pan, -1.0f, 1.0f) + 1.0f) * 0.25f * kPi;
                const float gL = std::cos (a) * 1.4142f, gR = std::sin (a) * 1.4142f;

                float energy = 0.0f;
                for (int i = i0; i < i0 + len; ++i)
                {
                    float x = 0.0f;
                    if (v.pulsePos < v.pulseLen)
                    {
                        x = v.pulseAmp * std::sin (kPi * (float) v.pulsePos / (float) v.pulseLen);
                        ++v.pulsePos;
                    }
                    float y = 0.0f;
                    for (int m = 0; m < s.modes; ++m)
                    {
                        const float re = v.re[m] * cr[m] - v.im[m] * ci[m] + x;
                        const float im = v.re[m] * ci[m] + v.im[m] * cr[m];
                        v.re[m] = re; v.im[m] = im;
                        y += s.amp[m] * im;
                    }
                    y *= s.modeLevel;

                    // noise: two-stage envelope (attack bloom, then decay) through the drum's filter
                    if (v.noiseTarget > 0.0f)
                    {
                        v.noiseEnv += (v.noiseTarget - v.noiseEnv) * v.noiseAtk;
                        if (v.noiseEnv >= 0.97f * v.noiseTarget) v.noiseTarget = 0.0f;
                    }
                    else
                        v.noiseEnv *= v.damp ? dampMul : v.noiseDec;
                    float lp, bp;
                    const float white = rng.next();
                    v.noiseFilter.tick (white, lp, bp);
                    const float nz = s.noiseType == 0 ? lp : (s.noiseType == 1 ? bp : white - v.noiseFilter.k * bp - lp);
                    y += nz * v.noiseEnv;

                    y = std::tanh (drive * y * loud * s.gain) * driveNorm;
                    const float yb = y - v.dcIn + dcCoef * v.dcOut;
                    v.dcIn = y; v.dcOut = yb;
                    L[i] += yb * gL;
                    R[i] += yb * gR;
                    energy += std::abs (yb);
                    v.pitchOffset *= glideDecay;
                }
                if (energy < 1e-6f && v.pulsePos >= v.pulseLen && v.noiseEnv < 1e-5f && v.noiseTarget <= 0.0f)
                {
                    v.active = false;
                    std::fill (std::begin (v.re), std::end (v.re), 0.0f);
                    std::fill (std::begin (v.im), std::end (v.im), 0.0f);
                }
            }
        }
    }

private:
    static constexpr int kCtrl = 16;

    struct Voice
    {
        const DrumSpec* spec = nullptr;
        bool active = false, damp = false;
        uint64_t lastUsed = 0;
        float re[kModes] {}, im[kModes] {};
        int pulseLen = 0, pulsePos = 0;
        float pulseAmp = 0;
        float noiseEnv = 0, noiseTarget = 0, noisePeak = 0, noiseAtk = 1, noiseDec = 0.99f;
        Svf noiseFilter;
        float pitchOffset = 0;
        float dcIn = 0, dcOut = 0;
    };

    float sr = 48000.0f;
    uint32_t rngSeed = 11;
    Rng rng;
    ChannelState ch;
    InstrumentParams params;
    Voice voices[kVoices];
    uint64_t counter = 0;
};

// Orchestral seating
struct Seat { float defaultPan; float reverbSend; float rearDelayMs; float rearLowpassHz; };
const Seat kSeats[NumInstruments] = {
    { -0.35f, 0.55f, 0.0f, 0.0f },     // horns: left-centre, bells face the back wall
    {  0.45f, 0.34f, 3.0f, 0.0f },     // trumpets: right, back rows
    {  0.22f, 0.34f, 3.0f, 0.0f },     // trombones: centre-right
    {  0.32f, 0.30f, 3.0f, 0.0f },     // tuba: centre-right
    {  0.00f, 0.62f, 7.0f, 8500.0f },  // timpani: centre-rear (later, darker, wetter)
    {  0.38f, 0.32f, 0.0f, 0.0f },     // celli + basses: front right
    { -0.42f, 0.32f, 0.0f, 0.0f },     // violins + violas: front left
    {  0.00f, 0.60f, 9.0f, 11000.0f }, // choir: risers behind the orchestra
    {  0.10f, 0.40f, 1.5f, 0.0f },     // oboe: centre
    {  0.08f, 0.58f, 7.0f, 9500.0f },  // percussion: rear
    { -0.10f, 0.42f, 1.5f, 0.0f },     // flute: centre-left
};

} // namespace

// ===========================================================================
const char* instrumentName (int i)
{
    static const char* names[] = { "Horn Ensemble", "Trumpets", "Trombones", "Tuba", "Timpani", "Low Strings",
                                   "High Strings", "Choir", "Oboe", "Percussion", "Flute" };
    return (i >= 0 && i < NumInstruments) ? names[i] : "";
}

const char* instrumentShortName (int i)
{
    static const char* names[] = { "Horns", "Trumpets", "Trombones", "Tuba", "Timpani", "Lo Strings",
                                   "Hi Strings", "Choir", "Oboe", "Perc", "Flute" };
    return (i >= 0 && i < NumInstruments) ? names[i] : "";
}

const char* instrumentId (int i)
{
    static const char* ids[] = { "horns", "trumpets", "trombones", "tuba", "timpani", "lowstrings",
                                 "highstrings", "choir", "oboe", "perc", "flute" };
    return (i >= 0 && i < NumInstruments) ? ids[i] : "";
}

bool isModalInstrument (int i) { return i == Timpani || i == Percussion; }

const std::vector<Preset>& factoryPresets()
{
    static const std::vector<Preset> presets = [] {
        std::vector<Preset> v;
        auto seated = [] (float bright, float atk, float rel) {
            std::array<InstrumentParams, NumInstruments> a {};
            for (int i = 0; i < NumInstruments; ++i)
            {
                auto& p = a[(size_t) i];
                p.pan = kSeats[i].defaultPan;
                p.brightness = bright;
                p.attack = atk;
                p.release = rel;
            }
            return a;
        };

        Preset full { "Bronze Age Hall", seated (0.5f, 0.5f, 0.5f), { 0.72f, 0.30f, -6.5f } };
        full.inst[Trumpets].levelDb = -1.5f;
        full.inst[Timpani].levelDb = 0.5f;
        full.inst[Choir].levelDb = 0.5f;
        full.inst[HighStrings].levelDb = -1.0f;
        full.inst[Percussion].levelDb = -0.5f;
        v.push_back (full);

        Preset forged { "Forged Steel (gritty)", seated (0.6f, 0.45f, 0.45f), { 0.6f, 0.24f, -6.0f } };
        for (auto& p : forged.inst) { p.drive = 0.72f; p.ensemble = 0.62f; }
        forged.inst[Percussion].levelDb = 1.0f;
        forged.inst[Trumpets].levelDb = -1.0f;
        v.push_back (forged);

        Preset dry { "Dry Studio", seated (0.58f, 0.45f, 0.4f), { 0.22f, 0.08f, -5.0f } };
        for (auto& p : dry.inst) p.pan *= 0.8f;
        dry.inst[Timpani].release = 0.42f;
        v.push_back (dry);

        Preset cav { "Cavern of Doom", seated (0.40f, 0.6f, 0.68f), { 1.0f, 0.52f, -5.5f } };
        for (auto& p : cav.inst) p.pan *= 1.15f;
        cav.inst[Timpani].release = 0.75f;
        cav.inst[Timpani].levelDb = 1.5f;
        cav.inst[Trumpets].levelDb = -2.0f;
        cav.inst[Choir].levelDb = 1.5f;
        v.push_back (cav);

        Preset tender { "Tender Chamber", seated (0.45f, 0.6f, 0.6f), { 0.55f, 0.34f, -1.5f } };
        for (auto& p : tender.inst) { p.vibrato = 0.6f; p.drive = 0.4f; }
        tender.inst[Oboe].levelDb = 1.5f;
        tender.inst[Flute].levelDb = 1.0f;
        tender.inst[Percussion].levelDb = -3.0f;
        v.push_back (tender);
        return v;
    }();
    return presets;
}

// ===========================================================================
struct OrchestraEngine::Impl
{
    float sr = 48000.0f;
    int maxBlock = 512;
    HybridSection hybrid[NumInstruments]; // used for every non-modal instrument
    TimpaniSection timp;
    PercussionSection kit;
    HallReverb reverb;
    Limiter limiter;
    InstrumentParams inst[NumInstruments];
    GlobalParams global;
    uint32_t mask = 0xFFFFFFFFu;
    int routing = -1;

    std::vector<float> secL, secR, sendL, sendR, wetL, wetR;
    DelayLine rearL[NumInstruments], rearR[NumInstruments];
    float rearLpL[NumInstruments] {}, rearLpR[NumInstruments] {};
    float smoothedLevel[NumInstruments] {};
    float smoothedPanL[NumInstruments] {}, smoothedPanR[NumInstruments] {};
    float smoothedMaster = 1.0f, smoothedDry = 1.0f, smoothedWet = 0.0f;
    bool firstBlock = true;

    ChannelState& channel (int i)
    {
        if (i == Timpani) return timp.channel();
        if (i == Percussion) return kit.channel();
        return hybrid[i].channel();
    }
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
    for (int i = 0; i < NumInstruments; ++i)
        if (! isModalInstrument (i)) m.hybrid[i].prepare (i, m.sr, 0xB4A55000u + (uint32_t) i * 7919u);
    m.timp.prepare (m.sr, 0x71A9A11u);
    m.kit.prepare (m.sr, 0x9E2C0FFu);
    m.reverb.prepare (m.sr);
    m.limiter.prepare (m.sr);
    const size_t n = (size_t) m.maxBlock;
    m.secL.assign (n, 0); m.secR.assign (n, 0);
    m.sendL.assign (n, 0); m.sendR.assign (n, 0);
    m.wetL.assign (n, 0); m.wetR.assign (n, 0);
    for (int i = 0; i < NumInstruments; ++i)
    {
        m.rearL[i].allocate ((int) (0.02f * m.sr));
        m.rearR[i].allocate ((int) (0.02f * m.sr));
    }
    reset();
}

void OrchestraEngine::reset()
{
    auto& m = *impl;
    for (int i = 0; i < NumInstruments; ++i)
        if (! isModalInstrument (i)) { m.hybrid[i].reset(); m.hybrid[i].setParams (m.inst[i]); }
    m.timp.reset();
    m.timp.setParams (m.inst[Timpani]);
    m.kit.reset();
    m.kit.setParams (m.inst[Percussion]);
    m.reverb.clear();
    m.limiter.clear();
    for (int i = 0; i < NumInstruments; ++i)
    {
        m.rearL[i].clear(); m.rearR[i].clear();
        m.rearLpL[i] = m.rearLpR[i] = 0;
    }
    m.firstBlock = true;
}

void OrchestraEngine::setInstrumentParams (int index, const InstrumentParams& p)
{
    if (index < 0 || index >= NumInstruments) return;
    impl->inst[index] = p;
    if (index == Timpani) impl->timp.setParams (p);
    else if (index == Percussion) impl->kit.setParams (p);
    else impl->hybrid[index].setParams (p);
}

const InstrumentParams& OrchestraEngine::getInstrumentParams (int index) const
{
    return impl->inst[std::max (0, std::min (NumInstruments - 1, index))];
}

void OrchestraEngine::setGlobalParams (const GlobalParams& p) { impl->global = p; }
const GlobalParams& OrchestraEngine::getGlobalParams() const { return impl->global; }
void OrchestraEngine::setInstrumentMask (uint32_t mask) { impl->mask = mask; }
void OrchestraEngine::setInputRouting (int r) { impl->routing = (r >= 0 && r < NumInstruments) ? r : -1; }
void OrchestraEngine::setPerformanceMode (bool on)
{
    for (int i = 0; i < NumInstruments; ++i) impl->hybrid[i].legato = on;
}
int OrchestraEngine::getLatencySamples() const { return impl->limiter.latency(); }
void OrchestraEngine::setLimiterBypassed (bool b) { impl->limiter.bypass = b; }

void OrchestraEngine::allNotesOff()
{
    for (int i = 0; i < NumInstruments; ++i)
        handleMidi ((uint8_t) (0xB0 | i), 123, 0);
}

void OrchestraEngine::handleMidi (uint8_t status, uint8_t d1, uint8_t d2)
{
    auto& m = *impl;
    const int type = status & 0xF0;
    int inst = status & 0x0F;
    if (m.routing >= 0) inst = m.routing;
    if (inst >= NumInstruments) return; // channels 12-16 are not used

    ChannelState& cs = m.channel (inst);

    if (type == 0x90 && d2 > 0)
    {
        if (inst == Timpani) m.timp.noteOn (d1, d2);
        else if (inst == Percussion) m.kit.noteOn (d1, d2);
        else m.hybrid[inst].noteOn (d1, d2);
    }
    else if (type == 0x80 || (type == 0x90 && d2 == 0))
    {
        if (! isModalInstrument (inst)) m.hybrid[inst].noteOff (d1);
        // drums ring freely; note-offs are ignored
    }
    else if (type == 0xE0)
    {
        const int value = ((int) d2 << 7) | (int) d1;
        cs.bend = (float) (value - 8192) / 8192.0f * cs.bendRange;
    }
    else if (type == 0xB0)
    {
        const float v = d2 / 127.0f;
        switch (d1)
        {
            case 1: cs.cc1 = v; break;
            case 2: cs.cc2 = v; break;
            case 74: cs.cc74 = v; break;
            case 101: cs.rpnMsb = d2; break;
            case 100: cs.rpnLsb = d2; break;
            case 6: if (cs.rpnMsb == 0 && cs.rpnLsb == 0) cs.bendRange = (float) std::min (24, (int) d2); break;
            case 7: cs.cc7 = v; break;
            case 11: cs.cc11 = v; break;
            case kVowelCC: cs.vowel = std::min (4, (int) d2); break;
            case 121: cs.resetControllers(); break;
            case 120:
            case 123:
                if (inst == Timpani) m.timp.allNotesOff();
                else if (inst == Percussion) m.kit.allNotesOff();
                else m.hybrid[inst].allNotesOff();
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
        if (s == Timpani) m.timp.render (m.secL.data(), m.secR.data(), n);
        else if (s == Percussion) m.kit.render (m.secL.data(), m.secR.data(), n);
        else m.hybrid[s].render (m.secL.data(), m.secR.data(), n);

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
        const float rearLp = (rear && kSeats[s].rearLowpassHz > 0.0f) ? 1.0f - std::exp (-kTwoPi * kSeats[s].rearLowpassHz / m.sr) : 1.0f;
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
                m.rearL[s].push (ol); m.rearR[s].push (orr);
                m.rearLpL[s] += (m.rearL[s].tap (rearDelay) - m.rearLpL[s]) * rearLp;
                m.rearLpR[s] += (m.rearR[s].tap (rearDelay) - m.rearLpR[s]) * rearLp;
                L[i] += m.rearLpL[s] * 0.9f;
                R[i] += m.rearLpR[s] * 0.9f;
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
