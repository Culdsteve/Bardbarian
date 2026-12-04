// Bardbarian - generative composer
//
// Structure of every cue:
//   bars    -> phrases of 4 bars, each style with its own metre cycle (e.g. 12/8 10/8 12/8 10/8)
//   phrases -> sections (Intro, A, A2, B, B2, Break, A3) chosen from the requested length
//   themes  -> two leitmotifs per cue (A and B), generated once from the seed and re-orchestrated
//              in every section, the way a film score re-uses its character themes
//   parts   -> ostinati, pads, fanfare calls, chant, percussion, written per style and section
//
// All randomness comes from a private xorshift generator, so a seed is reproducible everywhere.

#include "Composer.h"
#include "OrchestraEngine.h"

#include <algorithm>
#include <array>
#include <functional>
#include <cmath>
#include <cstdio>
#include <map>
#include <set>

namespace bard
{

// ===========================================================================
// names
// ===========================================================================
const char* styleName (int s)
{
    static const char* n[] = { "Forge March", "Wheel of Toil", "Riders of Wrath", "Steel Fanfare",
                               "Tender Oath", "Funeral Pyre", "Hyborian Battle" };
    return s >= 0 && s < NumStyles ? n[s] : "";
}

const char* styleDescription (int s)
{
    static const char* d[] = {
        "Mixed-metre war march: 12/8 (3+3+2+2+2) against 10/8 (3+3+2+2), horn theme, anvils, gran cassa",
        "Mechanical low-string ostinato that accelerates over the loop, layering up to full choir",
        "Barked Latin chant, the Dies Irae, tritones and bII chords over snare and toms",
        "Heroic brass in the relative major: open fifths, trumpet triplet calls, timpani rolls",
        "Rubato adagio: solo oboe, warm strings, a flute counter-line, quiet horns",
        "Elegy: legato choir, low-brass chorale, tam-tam swells, soft timpani rolls",
        "Asymmetric action: 7/8 and 9/8, sixteenth-note string ostinati, brass stabs, drums",
    };
    return s >= 0 && s < NumStyles ? d[s] : "";
}

const char* modeName (int m)
{
    static const char* n[] = { "Auto", "Aeolian", "Dorian", "Phrygian", "Harmonic minor" };
    return m >= 0 && m < NumModes ? n[m] : "";
}

const char* keyName (int pc)
{
    static const char* n[] = { "C", "C#", "D", "Eb", "E", "F", "F#", "G", "G#", "A", "Bb", "B" };
    return n[((pc % 12) + 12) % 12];
}

namespace
{
// ===========================================================================
// deterministic random numbers
// ===========================================================================
struct Rand
{
    uint32_t s;
    explicit Rand (uint32_t seed)
    {
        uint64_t z = (uint64_t) seed + 0x9E3779B97F4A7C15ull;     // splitmix64 scramble
        z = (z ^ (z >> 30)) * 0xBF58476D1CE4E5B9ull;
        z = (z ^ (z >> 27)) * 0x94D049BB133111EBull;
        z ^= z >> 31;
        s = (uint32_t) z ? (uint32_t) z : 0x1234567u;
    }
    uint32_t next() { s ^= s << 13; s ^= s >> 17; s ^= s << 5; return s; }
    double uni() { return (next() >> 8) * (1.0 / 16777216.0); }
    int range (int lo, int hi) { return lo + (int) (uni() * (hi - lo + 1)); }   // inclusive
    bool chance (double p) { return uni() < p; }
    template <typename T, size_t N> const T& pick (const T (&a)[N]) { return a[(size_t) range (0, (int) N - 1)]; }
    int weighted (const std::vector<double>& w)
    {
        double total = 0;
        for (double x : w) total += x;
        if (total <= 0) return 0;
        double r = uni() * total;
        for (size_t i = 0; i < w.size(); ++i) { r -= w[i]; if (r < 0) return (int) i; }
        return (int) w.size() - 1;
    }
};

constexpr int E8 = kPPQ / 2;      // eighth
constexpr int S16 = kPPQ / 4;     // sixteenth
constexpr int T8 = kPPQ / 3;      // eighth-note triplet
constexpr int T32 = kPPQ / 8;     // thirty-second

enum Section { SecIntro, SecA, SecA2, SecB, SecB2, SecBreak, SecA3 };

const int kScales[NumModes][7] = {
    { 0, 2, 3, 5, 7, 8, 10 },   // (auto - unused)
    { 0, 2, 3, 5, 7, 8, 10 },   // Aeolian
    { 0, 2, 3, 5, 7, 9, 10 },   // Dorian
    { 0, 1, 3, 5, 7, 8, 10 },   // Phrygian
    { 0, 2, 3, 5, 7, 8, 11 },   // harmonic minor
};

enum Quality { QPower, QMinor, QMajor, QDim };

struct Chord
{
    int root = 0;          // semitones above the key tonic
    int quality = QPower;
    std::vector<int> pcs() const
    {
        switch (quality)
        {
            case QMinor: return { root, root + 3, root + 7 };
            case QMajor: return { root, root + 4, root + 7 };
            case QDim:   return { root, root + 3, root + 6 };
            default:     return { root, root + 7 };
        }
    }
};

struct Bar
{
    int start = 0, length = 0, num = 4, den = 4;
    std::vector<int> groups;   // in eighths
    Chord chord;
    int section = SecA;
    int phrase = 0, inPhrase = 0;
    double energy = 0.7;
    std::vector<int> groupTicks() const
    {
        std::vector<int> t;
        int p = start;
        for (int g : groups) { t.push_back (p); p += g * E8; }
        return t;
    }
};

struct MeterDef { int num, den; std::vector<int> groups; };

struct StyleDef
{
    int defaultKey, defaultMode;
    double tempo;
    std::vector<MeterDef> cycle;   // four bars of one phrase
    bool slow;
};

const StyleDef& styleDef (int s)
{
    static const std::vector<StyleDef> defs = {
        { 7, ModeAeolian, 128.0, { { 12, 8, { 3, 3, 2, 2, 2 } }, { 10, 8, { 3, 3, 2, 2 } }, { 12, 8, { 3, 3, 2, 2, 2 } }, { 10, 8, { 3, 3, 2, 2 } } }, false },
        { 9, ModeAeolian, 96.0,  { { 4, 4, { 2, 2, 2, 2 } }, { 4, 4, { 2, 2, 2, 2 } }, { 4, 4, { 2, 2, 2, 2 } }, { 4, 4, { 2, 2, 2, 2 } } }, false },
        { 2, ModePhrygian, 100.0, { { 4, 4, { 2, 2, 2, 2 } }, { 3, 4, { 2, 2, 2 } }, { 4, 4, { 2, 2, 2, 2 } }, { 5, 4, { 2, 2, 2, 2, 2 } } }, false },
        { 7, ModeAeolian, 112.0, { { 4, 4, { 2, 2, 2, 2 } }, { 4, 4, { 2, 2, 2, 2 } }, { 4, 4, { 2, 2, 2, 2 } }, { 6, 4, { 2, 2, 2, 2, 2, 2 } } }, false },
        { 2, ModeDorian, 62.0,   { { 4, 4, { 2, 2, 2, 2 } }, { 4, 4, { 2, 2, 2, 2 } }, { 4, 4, { 2, 2, 2, 2 } }, { 4, 4, { 2, 2, 2, 2 } } }, true },
        { 0, ModeAeolian, 54.0,  { { 4, 4, { 2, 2, 2, 2 } }, { 4, 4, { 2, 2, 2, 2 } }, { 4, 4, { 2, 2, 2, 2 } }, { 4, 4, { 2, 2, 2, 2 } } }, true },
        { 4, ModeAeolian, 150.0, { { 7, 8, { 2, 2, 3 } }, { 7, 8, { 2, 2, 3 } }, { 7, 8, { 2, 2, 3 } }, { 9, 8, { 2, 2, 2, 3 } } }, false },
    };
    return defs[(size_t) std::max (0, std::min ((int) defs.size() - 1, s))];
}

// minor-key signatures by tonic pitch class
const int kMinorSharps[12] = { -3, 4, -1, -6, 1, -4, 3, -2, 5, 0, -5, 2 };

// Public-domain Latin (Dies Irae sequence, Requiem Mass), split into sung syllables
const char* kLatin[][6] = {
    { "Di", "es", "i", "rae", nullptr }, { "di", "es", "il", "la", nullptr }, { "sol", "vet", "sae", "clum", nullptr },
    { "in", "fa", "vil", "la", nullptr }, { "Tu", "ba", "mi", "rum", nullptr }, { "spar", "gens", "so", "num", nullptr },
    { "Rex", "tre", "men", "dae", nullptr }, { "Mors", "stu", "pe", "bit", nullptr }, { "Con", "fu", "ta", "tis", nullptr },
    { "La", "cri", "mo", "sa", nullptr }, { "Sal", "va", "me", nullptr }, { "Li", "be", "ra", "me", nullptr },
    { "Do", "mi", "ne", nullptr }, { "Ae", "ter", "na", nullptr }, { "San", "gui", "nis", nullptr }, { "Ma", "je", "sta", "tis", nullptr },
};

int vowelOf (const std::string& syl)
{
    for (char c : syl)
    {
        switch (c)
        {
            case 'a': case 'A': return 0;
            case 'e': case 'E': return 1;
            case 'i': case 'I': return 2;
            case 'o': case 'O': return 3;
            case 'u': case 'U': return 4;
            default: break;
        }
    }
    return 0;
}

// ===========================================================================
struct MelNote { int tick, length, step, velocity; bool accent; };   // tick relative to phrase start
using Melody = std::vector<MelNote>;

class Composer
{
public:
    Composer (const GenSettings& gs) : s (gs), rng (gs.seed * 2654435761u + (uint32_t) gs.style * 97u + 13u)
    {
        def = &styleDef (s.style);
        key = s.key >= 0 ? s.key % 12 : def->defaultKey;
        mode = s.mode > ModeAuto && s.mode < NumModes ? s.mode : def->defaultMode;
        tempo = s.tempo > 0 ? std::max (30.0, std::min (240.0, s.tempo)) : def->tempo;
        intensity = std::max (0.0f, std::min (1.0f, s.intensity));
        accel = s.accelerando < 0 ? s.style == StyleWheel : s.accelerando > 0;
        rubato = def->slow;
        for (int i = 0; i < 7; ++i) scale[i] = kScales[mode][i];
        // reference tonic for melodies and bass
        tonicMid = 60 + key;           if (tonicMid > 65) tonicMid -= 12;   // G3 .. F4
        bassRoot = 36 + key;           if (bassRoot > 43) bassRoot -= 12;   // E1 .. G2
    }

    GenResult run()
    {
        planBars();
        buildTempoMap();
        writeThemes();
        for (size_t p = 0; p < phraseSections.size(); ++p) writePhrase ((int) p);
        writeExpression();

        score.title = std::string ("Bardbarian - ") + styleName (s.style) + " in " + keyName (key) + " " + modeName (mode);
        score.keySharps = kMinorSharps[key] + (mode == ModeDorian ? 1 : mode == ModePhrygian ? -1 : 0);
        if (score.keySharps > 7) score.keySharps -= 12;
        if (score.keySharps < -7) score.keySharps += 12;
        score.keyMinor = true;
        score.tracks.clear();
        static const int gm[NumInstruments] = { 60, 56, 57, 58, 47, 42, 48, 52, 68, 0, 73 };
        for (int i = 0; i < NumInstruments; ++i)
        {
            Track& t = tracks[(size_t) i];
            t.name = instrumentName (i);
            t.instrument = i;
            t.gmProgram = gm[i];
            if (! t.notes.empty()) score.tracks.push_back (t);
        }
        score.tidy();

        GenResult r;
        r.score = score;
        r.keyUsed = key;
        r.modeUsed = mode;
        r.tempoUsed = tempo;
        r.summary = summary();
        return r;
    }

    PhrasePart theme (int which, int tonicMidi)
    {
        planBars();
        writeThemes();
        PhrasePart out;
        const Melody& m = which == 0 ? themeA : themeB;
        for (const auto& n : m)
            out.notes.push_back ({ n.tick, std::max (S16, (int) (n.length * 0.92)), stepPitch (n.step, tonicMidi), n.velocity });
        int t = 0;
        for (const auto& md : def->cycle)
        {
            out.meters.push_back ({ t, md.num, md.den });
            t += md.num * kPPQ * 4 / md.den;
        }
        out.lengthTicks = t;
        return out;
    }

    PhrasePart part (int instrument, int ticks)
    {
        GenResult r = run();
        PhrasePart out;
        int start = 0;
        for (size_t p = 0; p < phraseSections.size() && p < phraseStart.size(); ++p)
            if (phraseSections[p] == SecA) { start = phraseStart[p]; break; }
        const int len = std::max (1, r.score.lengthTicks);
        out.lengthTicks = ticks;
        for (const auto& t : r.score.tracks)
        {
            if (t.instrument != instrument) continue;
            // walk the loop as many times as needed to fill the window
            for (int pass = 0; pass * len < ticks + len; ++pass)
                for (const auto& n : t.notes)
                {
                    int at = n.tick - start + pass * len;
                    if (n.tick < start) at += len;
                    if (at < 0 || at >= ticks) continue;
                    out.notes.push_back ({ at, std::min (n.length, ticks - at), n.note, n.velocity });
                }
        }
        std::sort (out.notes.begin(), out.notes.end(), [] (const NoteEvent& a, const NoteEvent& b) { return a.tick < b.tick || (a.tick == b.tick && a.note < b.note); });
        out.notes.erase (std::unique (out.notes.begin(), out.notes.end(), [] (const NoteEvent& a, const NoteEvent& b) { return a.tick == b.tick && a.note == b.note; }), out.notes.end());
        for (const auto& m : r.score.meters)
        {
            int at = m.tick - start;
            if (at >= 0 && at < ticks) out.meters.push_back ({ at, m.numerator, m.denominator });
        }
        return out;
    }

private:
    // -----------------------------------------------------------------------
    GenSettings s;
    Rand rng;
    const StyleDef* def = nullptr;
    int key = 7, mode = ModeAeolian;
    double tempo = 120.0;
    float intensity = 0.75f;
    bool accel = false, rubato = false;
    int scale[7] {};
    int tonicMid = 55, bassRoot = 43;

    Score score;
    std::array<Track, NumInstruments> tracks;
    std::vector<Bar> bars;
    std::vector<int> phraseSections;
    std::vector<int> phraseStart;     // tick of each phrase
    std::vector<std::vector<Chord>> progA, progB;   // per variant
    Melody themeA, themeB, chantLine;
    std::vector<Chord> chordsA, chordsB, chordsA3;
    int ostinatoVariant = 0, percVariant = 0, callVariant = 0;
    std::map<int, int> lastVowelTick;
    int lyricWord = 0;

    // ---------------- pitch helpers ----------------
    int stepPitch (int step, int ref) const
    {
        const int oct = (int) std::floor (step / 7.0);
        const int deg = step - oct * 7;
        return ref + oct * 12 + scale[deg];
    }
    int pcOfStep (int step) const { return (scale[((step % 7) + 7) % 7]) % 12; }
    static int pcMod (int x) { return ((x % 12) + 12) % 12; }

    bool isChordTone (int step, const Chord& c) const
    {
        const int pc = pcOfStep (step);
        for (int x : c.pcs()) if (pcMod (x) == pc) return true;
        return false;
    }

    Chord diatonic (int degree) const
    {
        // substitute diminished triads that the progressions did not ask for
        int d = ((degree % 7) + 7) % 7;
        auto thirdOf = [this] (int dd) { return pcMod (scale[(dd + 2) % 7] - scale[dd]); };
        auto fifthOf = [this] (int dd) { return pcMod (scale[(dd + 4) % 7] - scale[dd]); };
        if (fifthOf (d) == 6)
        {
            if (mode == ModeDorian && d == 5) d = 3;
            else if (mode == ModePhrygian && d == 4) d = 6;
            else if (mode == ModeHarmonicMinor && d == 6) d = 4;
            else d = (d == 1) ? 3 : 6;
        }
        Chord c;
        c.root = scale[d];
        const int third = thirdOf (d), fifth = fifthOf (d);
        c.quality = fifth == 6 ? QDim : (third == 4 ? QMajor : QMinor);
        return c;
    }

    static Chord chromatic (int root, int q) { Chord c; c.root = pcMod (root); c.quality = q; return c; }

    int placeAbove (int pc, int lowest) const   // the first pitch of class pc (relative to key) >= lowest
    {
        int p = lowest + pcMod (key + pc - lowest);
        return p;
    }

    // ---------------- event helpers ----------------
    void note (int inst, int tick, int len, int pitch, int vel)
    {
        if (len <= 0) return;
        tracks[(size_t) inst].notes.push_back ({ tick, len, pitch, std::max (1, std::min (127, vel)) });
    }
    void cc (int inst, int tick, int ctl, int val) { tracks[(size_t) inst].ccs.push_back ({ tick, ctl, val }); }
    void sing (int tick, int len, int pitch, int vel, const std::string& syl)
    {
        auto it = lastVowelTick.find (tick);
        if (it == lastVowelTick.end())
        {
            cc (Choir, tick, kVowelCC, vowelOf (syl));
            tracks[Choir].lyrics.push_back ({ tick, syl });
            lastVowelTick[tick] = 1;
        }
        note (Choir, tick, len, pitch, vel);
    }
    int vel (double base, double energy, double accent = 0.0) const
    {
        const double e = 0.55 + 0.45 * energy;
        return (int) std::lround (std::min (127.0, base * e * (0.8 + 0.25 * intensity) + accent));
    }

    // =======================================================================
    // form
    // =======================================================================
    std::vector<int> sectionPlan (int n) const
    {
        std::vector<int> p;
        switch (n)
        {
            case 1: p = { SecA2 }; break;
            case 2: p = { SecA, SecA3 }; break;
            case 3: p = { SecIntro, SecA, SecA3 }; break;
            case 4: p = { SecIntro, SecA, SecB, SecA3 }; break;
            case 5: p = { SecIntro, SecA, SecA2, SecB, SecA3 }; break;
            case 6: p = { SecIntro, SecA, SecA2, SecB, SecB2, SecA3 }; break;
            default:
            {
                p = { SecIntro, SecA, SecA2, SecB, SecBreak, SecB2, SecA3 };
                bool flip = false;
                while ((int) p.size() < n)
                {
                    p.insert (p.end() - 1, flip ? SecA2 : SecB);
                    flip = ! flip;
                }
                break;
            }
        }
        if (def->slow)
            for (auto& x : p) if (x == SecBreak) x = SecB2;
        return p;
    }

    double sectionEnergy (int sec) const
    {
        static const double e[] = { 0.45, 0.62, 0.78, 0.7, 0.82, 0.86, 1.0 };
        return 0.3 + 0.7 * e[sec] * (0.55 + 0.45 * intensity);
    }

    int phraseTicks() const
    {
        int t = 0;
        for (const auto& m : def->cycle) t += m.num * kPPQ * 4 / m.den;
        return t;
    }

    void planBars()
    {
        // pick the progressions first (they are part of the leitmotif identity)
        pickProgressions();
        ostinatoVariant = rng.range (0, 2);
        percVariant = rng.range (0, 2);
        callVariant = rng.range (0, 2);

        const double target = std::max (30.0, std::min (120.0, s.lengthSeconds));
        const int pt = phraseTicks();
        double phraseSec = (double) pt / kPPQ * 60.0 / tempo * (rubato ? 1.06 : 1.0);
        int n = std::max (1, (int) std::lround (target / phraseSec));
        for (int iter = 0; iter < 8; ++iter)
        {
            layout (n);
            buildTempoMap();
            const double len = score.lengthSeconds();
            if (len > 120.5 && n > 1) { --n; continue; }
            if (len < 29.5) { ++n; continue; }
            break;
        }
    }

    void layout (int n)
    {
        bars.clear();
        phraseStart.clear();
        phraseSections = sectionPlan (n);
        int tick = 0;
        for (int p = 0; p < n; ++p)
        {
            phraseStart.push_back (tick);
            const int sec = phraseSections[(size_t) p];
            const auto& prog = (sec == SecB || sec == SecB2) ? chordsB : (sec == SecA3 || p == n - 1) ? chordsA3 : chordsA;
            for (int b = 0; b < 4; ++b)
            {
                const auto& m = def->cycle[(size_t) b];
                Bar bar;
                bar.start = tick;
                bar.num = m.num;
                bar.den = m.den;
                bar.groups = m.groups;
                bar.length = m.num * kPPQ * 4 / m.den;
                bar.chord = prog[(size_t) b];
                bar.section = sec;
                bar.phrase = p;
                bar.inPhrase = b;
                bar.energy = sectionEnergy (sec) * (b == 3 ? 1.04 : 1.0);
                bars.push_back (bar);
                tick += bar.length;
            }
        }
        score.lengthTicks = tick;
        score.meters.clear();
        for (const auto& b : bars)
            if (score.meters.empty() || score.meters.back().numerator != b.num || score.meters.back().denominator != b.den)
                score.meters.push_back ({ b.start, b.num, b.den });
    }

    void pickProgressions()
    {
        const int s0 = s.style;
        auto dia = [this] (std::initializer_list<int> d) { std::vector<Chord> v; for (int x : d) v.push_back (diatonic (x)); return v; };
        if (s0 == StyleDoom)
        {
            const int a = rng.range (0, 1);
            chordsA = a == 0 ? std::vector<Chord> { chromatic (0, QMinor), chromatic (1, QMajor), chromatic (0, QMinor), chromatic (8, QMajor) }
                             : std::vector<Chord> { chromatic (0, QMinor), chromatic (8, QMajor), chromatic (1, QMajor), chromatic (7, QMajor) };
            chordsB = { chromatic (0, QPower), chromatic (6, QPower), chromatic (1, QMajor), chromatic (7, QMajor) };
            chordsA3 = { chromatic (0, QMinor), chromatic (6, QPower), chromatic (1, QMajor), chromatic (7, QMajor) };
            return;
        }
        if (s0 == StyleFanfare)
        {
            const int a = rng.range (0, 2);
            chordsA = a == 0 ? dia ({ 2, 6, 2, 5 }) : a == 1 ? dia ({ 2, 5, 6, 2 }) : dia ({ 2, 6, 5, 6 });
            chordsB = rng.chance (0.5) ? dia ({ 0, 5, 3, 6 }) : dia ({ 0, 3, 5, 6 });
            chordsA3 = dia ({ 2, 6, 5, 6 });
            for (auto& c : chordsA3) if (c.quality == QMinor || c.quality == QMajor) {}   // keep thirds: major colour
            return;
        }
        static const int aOpts[][4] = { { 0, 6, 5, 6 }, { 0, 5, 6, 0 }, { 0, 3, 6, 0 }, { 0, 5, 2, 6 }, { 0, 6, 3, 4 }, { 0, 2, 6, 0 } };
        static const int bOpts[][4] = { { 2, 6, 5, 6 }, { 5, 2, 6, 6 }, { 2, 6, 3, 4 }, { 5, 6, 2, 6 } };
        static const int endOpts[][4] = { { 0, 6, 5, 6 }, { 0, 5, 6, 4 }, { 0, 3, 5, 6 } };
        const auto& a = aOpts[rng.range (0, 5)];
        const auto& b = bOpts[rng.range (0, 3)];
        const auto& e = endOpts[rng.range (0, 2)];
        chordsA = dia ({ a[0], a[1], a[2], a[3] });
        chordsB = dia ({ b[0], b[1], b[2], b[3] });
        chordsA3 = dia ({ e[0], e[1], e[2], e[3] });
        if (s0 == StyleForge || s0 == StyleBattle || s0 == StyleWheel)
        {
            // brass power: open fifths on everything but the relative-major lift
            for (auto& c : chordsA) c.quality = QPower;
            for (auto& c : chordsA3) c.quality = QPower;
        }
    }

    // =======================================================================
    // tempo map: constant, accelerando, or rubato
    // =======================================================================
    void buildTempoMap()
    {
        score.tempos.clear();
        if (! accel && ! rubato)
        {
            score.tempos.push_back ({ 0, tempo });
            return;
        }
        Rand r (s.seed ^ 0x51ED270Bu);
        const int total = score.lengthTicks;
        const int phraseLen = phraseTicks();
        for (int t = 0; t < total; t += kPPQ)
        {
            double bpm = tempo;
            if (accel)
            {
                const double x = (double) t / std::max (1, total);
                bpm = tempo * (0.82 + 0.34 * x);          // ~ 79 -> 111 at 96 BPM
            }
            else
            {
                const int inPhrase = t % std::max (1, phraseLen);
                const int beatsLeft = (phraseLen - inPhrase) / kPPQ;
                bpm = tempo * (1.0 + 0.035 * std::sin (t / (double) kPPQ * 0.86) + (r.uni() - 0.5) * 0.03);
                if (beatsLeft == 2) bpm *= 0.9;           // breathe into the cadence
                if (beatsLeft == 1) bpm *= 0.78;
            }
            score.tempos.push_back ({ t, std::round (bpm * 100.0) / 100.0 });
        }
    }

    // =======================================================================
    // themes (leitmotifs)
    // =======================================================================
    struct MelProfile
    {
        int lo, hi;            // step range around the reference tonic
        int start;             // first step
        double leap;           // probability of 4th / 5th leaps on strong beats
        double density;        // 0 = long notes .. 1 = busy
        bool slow;
    };

    std::vector<int> rhythmForBar (const Bar& b, const MelProfile& prof, bool endOfHalf)
    {
        std::vector<int> r;   // durations in eighths
        if (prof.slow)
        {
            const int beats = b.num * 4 / b.den;   // quarter beats
            const int total = beats * 2;
            if (endOfHalf)
            {
                static const std::vector<std::vector<int>> endT = { { 2, 6 }, { 8 }, { 3, 1, 4 }, { 2, 2, 4 } };
                r = endT[(size_t) rng.range (0, 3)];
            }
            else
            {
                static const std::vector<std::vector<int>> t = { { 3, 1, 2, 2 }, { 2, 2, 4 }, { 4, 2, 2 }, { 3, 1, 4 }, { 2, 1, 1, 4 }, { 6, 2 }, { 2, 2, 2, 2 } };
                r = t[(size_t) rng.range (0, (int) t.size() - 1)];
                if (prof.density < 0.4 && rng.chance (0.4)) r = { 4, 4 };
            }
            int sum = 0;
            for (int x : r) sum += x;
            if (sum != total) r = { total };
            return r;
        }
        for (size_t g = 0; g < b.groups.size(); ++g)
        {
            const int len = b.groups[g];
            const bool last = g + 1 == b.groups.size();
            if (endOfHalf && last)
            {
                // the phrase lands: merge with the previous group into one long note
                if (! r.empty() && rng.chance (0.75))
                {
                    int prevGroup = b.groups[g - 1];
                    int removed = 0;
                    while (removed < prevGroup && ! r.empty()) { removed += r.back(); r.pop_back(); }
                    r.push_back (removed + len);
                }
                else r.push_back (len);
                continue;
            }
            if (len == 3)
            {
                const double busy = prof.density;
                const std::vector<double> w { 1.4 - busy, 0.6 + busy * 0.5, 0.8, 0.3 + busy };
                switch (rng.weighted (w))
                {
                    case 0: r.push_back (3); break;
                    case 1: r.push_back (2); r.push_back (1); break;
                    case 2: r.push_back (1); r.push_back (2); break;
                    default: r.push_back (1); r.push_back (1); r.push_back (1); break;
                }
            }
            else if (len == 2)
            {
                if (rng.chance (0.35 + prof.density * 0.4)) { r.push_back (1); r.push_back (1); }
                else r.push_back (2);
            }
            else r.push_back (len);
        }
        return r;
    }

    int chooseStrong (int prev, const Chord& c, const MelProfile& prof)
    {
        std::vector<int> cand;
        std::vector<double> w;
        for (int st = prev - 5; st <= prev + 5; ++st)
        {
            if (st < prof.lo || st > prof.hi || ! isChordTone (st, c)) continue;
            const int d = std::abs (st - prev);
            double wt = d == 0 ? 0.6 : d <= 2 ? 2.0 : (d == 3 || d == 4) ? 0.5 + prof.leap * 3.0 : 0.4;
            cand.push_back (st);
            w.push_back (wt);
        }
        if (cand.empty()) return std::max (prof.lo, std::min (prof.hi, prev));
        return cand[(size_t) rng.weighted (w)];
    }

    int nearestWhere (int from, const MelProfile& prof, const std::function<bool (int)>& ok)
    {
        for (int d = 0; d <= 7; ++d)
        {
            if (from - d >= prof.lo && ok (from - d)) return from - d;
            if (from + d <= prof.hi && ok (from + d)) return from + d;
        }
        return from;
    }

    Melody makeMelody (const std::vector<Chord>& chords, const MelProfile& prof)
    {
        Melody m;
        int prev = prof.start;
        int dir = 1;
        int tick = 0;
        std::vector<int> barStart;
        std::vector<std::vector<int>> rhythms;
        for (int b = 0; b < 4; ++b)
        {
            Bar bar;
            const auto& md = def->cycle[(size_t) b];
            bar.num = md.num; bar.den = md.den; bar.groups = md.groups;
            barStart.push_back (tick);
            // bar 3 repeats bar 1's rhythm when the metres match (motivic sequence)
            if (b == 2 && def->cycle[0].num == md.num && def->cycle[0].den == md.den && rng.chance (0.8))
                rhythms.push_back (rhythms[0]);
            else
                rhythms.push_back (rhythmForBar (bar, prof, b == 1 || b == 3));
            tick += md.num * kPPQ * 4 / md.den;
        }

        const int seqShift = rng.chance (0.5) ? 1 : (rng.chance (0.5) ? 2 : -1);
        for (int b = 0; b < 4; ++b)
        {
            const Chord& c = chords[(size_t) b];
            const auto& md = def->cycle[(size_t) b];
            std::set<int> groupStarts;
            { int p = 0; for (int g : md.groups) { groupStarts.insert (p); p += g; } }

            int pos = 0;   // eighths in bar
            const auto& rh = rhythms[(size_t) b];
            for (size_t i = 0; i < rh.size(); ++i)
            {
                const int durE = rh[i];
                const bool strong = groupStarts.count (pos) > 0;
                const bool lastOfBar = i + 1 == rh.size();
                int st;
                if (b == 0 && i == 0) st = prof.start;
                else if (b == 2 && rhythms[2] == rhythms[0] && i < m.size() && i < rh.size() && ! lastOfBar)
                {
                    // sequence: bar 1's pitches shifted
                    st = m[i].step + seqShift;
                    if (! isChordTone (st, c) && strong) st = chooseStrong (st, c, prof);
                }
                else if (lastOfBar && b == 1)
                    st = nearestWhere (prev, prof, [&] (int x) { return isChordTone (x, c) && pcMod (pcOfStep (x)) != pcMod (scale[0]); });
                else if (lastOfBar && b == 3)
                    st = nearestWhere (prev, prof, [&] (int x) { return pcOfStep (x) == pcMod (c.root) || (pcOfStep (x) == 0 && rng.chance (0.3)); });
                else if (strong)
                    st = chooseStrong (prev, c, prof);
                else
                {
                    if (prev >= prof.hi - 1) dir = -1;
                    else if (prev <= prof.lo + 1) dir = 1;
                    else if (rng.chance (0.3)) dir = -dir;
                    st = prev + dir * (rng.chance (0.85) ? 1 : 2);
                }
                st = std::max (prof.lo, std::min (prof.hi, st));
                const bool accent = strong && (durE >= 2 || pos == 0);
                m.push_back ({ barStart[(size_t) b] + pos * E8, durE * E8, st, accent ? 112 : 96, accent });
                prev = st;
                pos += durE;
            }
        }
        return m;
    }

    void writeThemes()
    {
        const bool slow = def->slow;
        MelProfile pa { -2, 9, rng.chance (0.6) ? 0 : 4, slow ? 0.2 : 0.55, slow ? 0.45 : 0.5, slow };
        MelProfile pb { 0, 11, 2, slow ? 0.25 : 0.6, slow ? 0.5 : 0.6, slow };
        if (s.style == StyleFanfare) { pa.start = 2; pa.leap = 0.75; pa.lo = 0; pa.hi = 11; }
        if (s.style == StyleDoom) { pa.leap = 0.3; pa.density = 0.35; pa.hi = 7; }
        if (s.style == StyleBattle) { pa.density = 0.75; }
        themeA = makeMelody (chordsA, pa);
        themeB = makeMelody (chordsB, pb);
    }

    // =======================================================================
    // part writers
    // =======================================================================
    void playMelody (int inst, const Melody& m, int phraseTick, int ref, int octave, double energy, double legato,
                     double velScale = 1.0, int stepShift = 0)
    {
        for (const auto& n : m)
        {
            const int pitch = stepPitch (n.step + stepShift, ref) + 12 * octave;
            const int len = (int) (n.length * legato);
            note (inst, phraseTick + n.tick, std::max (S16, len), pitch, vel (n.velocity * velScale, energy, n.accent ? 6 : 0));
        }
    }

    void singMelody (const Melody& m, int phraseTick, int ref, int octave, double energy, bool latin)
    {
        int word = rng.range (0, (int) (sizeof (kLatin) / sizeof (kLatin[0])) - 1), syl = 0;
        for (const auto& n : m)
        {
            std::string text = "Ah";
            if (latin)
            {
                if (! kLatin[word][syl]) { word = (word + 1) % (int) (sizeof (kLatin) / sizeof (kLatin[0])); syl = 0; }
                text = kLatin[word][syl++];
            }
            const int pitch = stepPitch (n.step, ref) + 12 * octave;
            const int len = (int) (n.length * 0.95);
            const int v = vel (n.velocity * 0.95, energy);
            sing (phraseTick + n.tick, len, pitch, v, text);
            sing (phraseTick + n.tick, len, pitch - 12, v - 6, text);   // tenors + basses an octave below
        }
    }

    void openFifths (int inst, const Bar& b, int lowest, int vel0, double lenFactor, bool octave = true, int at = -1, int len = -1)
    {
        const int r = placeAbove (b.chord.root, lowest);
        const int t = at < 0 ? b.start : at;
        const int l = len < 0 ? (int) (b.length * lenFactor) : len;
        note (inst, t, l, r, vel0);
        note (inst, t, l, r + 7, vel0 - 4);
        if (octave) note (inst, t, l, r + 12, vel0 - 6);
    }

    void triad (int inst, const Bar& b, int lowest, int vel0, double lenFactor, int at = -1, int len = -1)
    {
        const auto pcs = b.chord.pcs();
        const int t = at < 0 ? b.start : at;
        const int l = len < 0 ? (int) (b.length * lenFactor) : len;
        int base = placeAbove (pcs[0], lowest);
        note (inst, t, l, base, vel0);
        for (size_t i = 1; i < pcs.size(); ++i)
        {
            int p = placeAbove (pcs[i], base + 1);
            note (inst, t, l, p, vel0 - 5);
        }
        if (pcs.size() == 2) note (inst, t, l, base + 12, vel0 - 6);
    }

    void choirPad (const Bar& b, const std::string& syl, int vel0, double lenFactor = 0.98)
    {
        const int r = placeAbove (b.chord.root, 48);
        const int l = (int) (b.length * lenFactor);
        sing (b.start, l, r - 12 >= 40 ? r - 12 : r, vel0 - 6, syl);   // basses
        sing (b.start, l, r + 7, vel0 - 4, syl);
        sing (b.start, l, r + 12, vel0, syl);
        if (b.chord.quality == QMinor || b.chord.quality == QMajor)
            sing (b.start, l, placeAbove (b.chord.pcs()[1], r + 12), vel0 - 8, syl);
    }

    void timpaniRoll (int tick, int len, int pitch, int v0, int v1)
    {
        const int n = std::max (1, len / T32);
        for (int i = 0; i < n; ++i)
        {
            const double x = (double) i / std::max (1, n - 1);
            note (Timpani, tick + i * T32, T32, pitch, (int) std::lround (v0 + (v1 - v0) * x) + ((i & 1) ? -3 : 0));
        }
    }

    void snareRoll (int tick, int len, int v0, int v1)
    {
        const int n = std::max (1, len / T32);
        for (int i = 0; i < n; ++i)
        {
            const double x = (double) i / std::max (1, n - 1);
            note (Percussion, tick + i * T32, T32 / 2, perc::Snare, (int) std::lround (v0 + (v1 - v0) * x) + ((i & 1) ? -6 : 0));
        }
    }

    int timpRoot (const Chord& c) const { return placeAbove (c.root, 40); }      // E2 .. D#3
    int timpTonic() const { return placeAbove (0, 38); }
    int timpFifth() const { int f = placeAbove (7, 38); return f; }

    // ---------------- trumpet calls: triplet figures in the theme's long notes ----------------
    void trumpetCalls (const Bar& b, const Melody& theme, int phraseTick, double energy)
    {
        // find a theme note of >= 3 eighths in this bar: answer it
        const int barRel = b.start - phraseTick;
        for (const auto& n : theme)
        {
            if (n.tick < barRel || n.tick >= barRel + b.length || n.length < 3 * E8) continue;
            const int at = phraseTick + n.tick + E8;
            const int r = placeAbove (b.chord.root, 62);
            const int f = r + 7 > 81 ? r - 5 : r + 7;
            const int v = vel (118, energy);
            switch (callVariant)
            {
                case 0: // da-da-da DAA
                    note (Trumpets, at, T8 / 2, r, v - 8); note (Trumpets, at + T8, T8 / 2, r, v - 8); note (Trumpets, at + 2 * T8, T8 / 2, r, v - 6);
                    note (Trumpets, at + E8 * 1, E8 + E8 / 2, f, v);
                    break;
                case 1: // ta-ta-TAA rising
                    note (Trumpets, at, T8 / 2, r, v - 8); note (Trumpets, at + T8, T8 / 2, f - 7 + 5 > r ? r + 5 : r, v - 8); note (Trumpets, at + 2 * T8, E8, f, v);
                    break;
                default: // fifth-octave
                    note (Trumpets, at, E8 / 2, f, v - 6); note (Trumpets, at + E8 / 2 + S16 / 2, S16, f, v - 10); note (Trumpets, at + E8, E8 + E8 / 2, r + 12 <= 84 ? r + 12 : r, v);
                    break;
            }
            return;
        }
    }

    // =======================================================================
    // phrase writer per style
    // =======================================================================
    void writePhrase (int p)
    {
        const int sec = phraseSections[(size_t) p];
        const int pt = phraseStart[(size_t) p];
        const bool isB = sec == SecB || sec == SecB2;
        const Melody& theme = isB ? themeB : themeA;
        std::vector<const Bar*> pb;
        for (const auto& b : bars) if (b.phrase == p) pb.push_back (&b);
        const double energy = pb.front()->energy;

        switch (s.style)
        {
            case StyleForge:   forgePhrase (sec, pt, pb, theme, energy); break;
            case StyleWheel:   wheelPhrase (sec, pt, pb, theme, energy); break;
            case StyleDoom:    doomPhrase (sec, pt, pb, theme, energy); break;
            case StyleFanfare: fanfarePhrase (sec, pt, pb, theme, energy); break;
            case StyleTender:  tenderPhrase (sec, pt, pb, theme, energy); break;
            case StylePyre:    pyrePhrase (sec, pt, pb, theme, energy); break;
            default:           battlePhrase (sec, pt, pb, theme, energy); break;
        }
    }

    bool perc() const { return s.percussion; }
    bool choir() const { return s.choir; }

    // ---------------- FORGE: 12/8 + 10/8 war march ----------------
    void forgePhrase (int sec, int pt, const std::vector<const Bar*>& pb, const Melody& theme, double e)
    {
        const bool isB = sec == SecB || sec == SecB2;
        for (const Bar* bp : pb)
        {
            const Bar& b = *bp;
            const auto gt = b.groupTicks();
            const int root = placeAbove (b.chord.root, bassRoot - 2);

            // low strings + basses: the gear-like ostinato
            for (size_t g = 0; g < b.groups.size(); ++g)
            {
                const int t = gt[g];
                if (b.groups[g] == 3)
                {
                    if (ostinatoVariant == 0) { note (LowStrings, t, E8 - 30, root, vel (122, e)); note (LowStrings, t + E8, E8 - 40, root, vel (96, e)); note (LowStrings, t + 2 * E8, E8 - 40, root + 7, vel (104, e)); }
                    else if (ostinatoVariant == 1) { note (LowStrings, t, 2 * E8 - 40, root, vel (122, e)); note (LowStrings, t + 2 * E8, E8 - 40, root + 12, vel (100, e)); }
                    else { note (LowStrings, t, E8 - 30, root, vel (122, e)); note (LowStrings, t + E8, E8 - 40, root + 12, vel (98, e)); note (LowStrings, t + 2 * E8, E8 - 40, root + 10, vel (100, e)); }
                    note (LowStrings, t, E8 - 30, root + 12, vel (110, e));
                }
                else
                {
                    note (LowStrings, t, E8 - 40, root, vel (112, e));
                    note (LowStrings, t + E8, E8 - 40, (g % 2) ? root + 7 : root + 12, vel (98, e));
                }
            }

            // tuba + trombones
            if (sec != SecIntro || b.inPhrase >= 2)
            {
                note (Tuba, gt[0], 3 * E8 - 60, root, vel (118, e));
                note (Tuba, gt[1], 3 * E8 - 60, root, vel (106, e));
                openFifths (Trombones, b, 45, vel (isB ? 104 : 118, e), 0.0, false, gt[0], 2 * E8);
                openFifths (Trombones, b, 45, vel (96, e), 0.0, false, gt[1], (b.length - (gt[1] - b.start)) - 40);
            }

            // timpani on every group, accents on the 3s
            if (perc())
            {
                for (size_t g = 0; g < b.groups.size(); ++g)
                {
                    const int p = b.groups[g] == 3 ? timpRoot (b.chord) : (g % 2 ? timpFifth() : timpRoot (b.chord));
                    note (Timpani, gt[g], E8, p, vel (b.groups[g] == 3 ? 124 : 100, e));
                    if (b.groups[g] == 2 && e > 0.75 && rng.chance (0.5)) note (Timpani, gt[g] + E8, E8, p, vel (88, e));
                }
                note (Percussion, gt[0], E8, perc::GranCassa, vel (124, e));
                note (Percussion, gt[1], E8, perc::GranCassa, vel (110, e));
                for (size_t g = 2; g < b.groups.size(); ++g)
                {
                    note (Percussion, gt[g], S16, perc::TenorDrum, vel (104, e));
                    note (Percussion, gt[g] + E8, S16, perc::TenorDrum, vel (84, e));
                    if (e > 0.7 && percVariant > 0) note (Percussion, gt[g] + E8 + S16, S16, perc::TenorDrum, vel (76, e));
                }
                const bool anvilEvery = sec == SecA2 || sec == SecA3 || sec == SecBreak || sec == SecB2;
                if (anvilEvery || b.inPhrase % 2 == 0) note (Percussion, gt[0], E8, perc::AnvilHigh, vel (118, e));
                if ((sec == SecA3 || sec == SecBreak) && b.groups.size() == 5) note (Percussion, gt[2], E8, perc::AnvilLow, vel (110, e));
                if (b.inPhrase == 3 && e > 0.6) snareRoll (gt.back(), b.start + b.length - gt.back(), 60, 112);
                if (b.inPhrase == 0 && (sec == SecA3 || sec == SecB || sec == SecA2))
                {
                    note (Percussion, b.start, kPPQ * 2, perc::Cymbal, vel (112, e));
                    if (sec == SecA3) note (Percussion, b.start, kPPQ * 4, perc::TamTam, vel (100, e));
                }
            }

            // choir
            if (choir())
            {
                if (sec == SecA2 || sec == SecB) choirPad (b, b.inPhrase % 2 ? "O" : "Ah", vel (96, e));
                if (sec == SecBreak)
                    for (size_t g = 0; g < b.groups.size(); ++g)
                        if (b.groups[g] == 3) sing (gt[g], E8, placeAbove (b.chord.root, 48), vel (124, e), g == 0 ? "Ha" : "Hoh");
            }
            // high strings: sustained fifths high in the B lift
            if (isB) openFifths (HighStrings, b, 62, vel (92, e), 0.97);
        }

        // themes
        if (sec == SecA || sec == SecA2 || sec == SecA3)
        {
            playMelody (Horns, theme, pt, tonicMid, 0, e, 0.9);
            if (sec == SecA3) { playMelody (Horns, theme, pt, tonicMid, -1, e, 0.9, 0.95); playMelody (Trombones, theme, pt, tonicMid, -1, e, 0.85, 0.9); }
            if (sec != SecA) playMelody (HighStrings, theme, pt, tonicMid, 1, e, 0.95, 0.85);
            if (sec == SecA3 && choir()) singMelody (theme, pt, tonicMid, 0, e, true);
            if (sec != SecA) for (const Bar* b : pb) trumpetCalls (*b, theme, pt, e);
        }
        else if (sec == SecB || sec == SecB2)
        {
            playMelody (Horns, theme, pt, tonicMid, 0, e, 0.92);
            playMelody (Trumpets, theme, pt, tonicMid, 0, e, 0.85, 0.9);
            if (sec == SecB2 && choir()) singMelody (theme, pt, tonicMid, 0, e, false);
        }
    }

    // ---------------- WHEEL: accelerating ostinato ----------------
    void wheelPhrase (int sec, int pt, const std::vector<const Bar*>& pb, const Melody& theme, double e)
    {
        static const int pat[3][8] = { { 0, 0, 7, 0, 8, 0, 7, 0 }, { 0, 12, 7, 0, 3, 0, 7, 5 }, { 0, 0, 3, 0, 7, 0, 5, 3 } };
        const int layer = sec == SecIntro ? 0 : sec == SecA ? 1 : (sec == SecA2 || sec == SecB) ? 2 : 3;
        for (const Bar* bp : pb)
        {
            const Bar& b = *bp;
            const int root = placeAbove (b.chord.root, bassRoot);
            for (int i = 0; i < 8; ++i)
            {
                const int t = b.start + i * E8;
                const int iv = pat[ostinatoVariant][i];
                note (LowStrings, t, E8 - 40, root + (iv == 8 ? 8 : iv), vel (i % 4 == 0 ? 118 : 96, e));
                note (LowStrings, t, E8 - 40, root + (iv == 8 ? 8 : iv) + 12, vel (i % 4 == 0 ? 108 : 88, e));
            }
            if (perc())
            {
                for (int beat = 0; beat < 4; ++beat)
                {
                    const int t = b.start + beat * kPPQ;
                    if (beat % 2 == 0) { note (Percussion, t, E8, perc::GranCassa, vel (118, e)); note (Timpani, t, E8, timpRoot (b.chord), vel (116, e)); }
                    else if (layer >= 1) note (Percussion, t, E8, beat == 3 ? perc::AnvilHigh : perc::AnvilLow, vel (beat == 3 ? 112 : 96, e));
                    if (layer >= 3) { note (Percussion, t, S16, perc::Snare, vel (92, e)); note (Percussion, t + E8, S16, perc::Snare, vel (72, e)); }
                }
                if (b.inPhrase == 3 && layer >= 2) timpaniRoll (b.start + 2 * kPPQ, 2 * kPPQ, timpTonic(), 60, 118);
                if (b.inPhrase == 0 && layer >= 2) note (Percussion, b.start, kPPQ * 4, perc::TamTam, vel (92, e));
            }
            if (layer >= 1) { note (Tuba, b.start, b.length - 60, root, vel (100, e)); }
            if (layer >= 2) { openFifths (Trombones, b, 45, vel (100, e), 0.95); triad (HighStrings, b, 60, vel (88, e), 0.97); }
            if (layer >= 2 && choir()) choirPad (b, b.inPhrase % 2 ? "O" : "Ah", vel (sec == SecA3 ? 104 : 90, e));
        }
        if (layer >= 1) playMelody (Horns, theme, pt, tonicMid, 0, e, 0.95);
        if (layer >= 3) { playMelody (HighStrings, theme, pt, tonicMid, 1, e, 0.95, 0.9); for (const Bar* b : pb) trumpetCalls (*b, theme, pt, e); }
        if (layer >= 3 && choir()) singMelody (theme, pt, tonicMid, 0, e, true);
    }

    // ---------------- DOOM: Latin chant, Dies Irae, tritones ----------------
    void doomPhrase (int sec, int pt, const std::vector<const Bar*>& pb, const Melody& theme, double e)
    {
        for (const Bar* bp : pb)
        {
            const Bar& b = *bp;
            const auto gt = b.groupTicks();
            const int root = placeAbove (b.chord.root, bassRoot);
            const int beats = (int) b.groups.size();

            // low strings: ominous repeated eighths with a b2 neighbour
            for (int i = 0; i < beats * 2; ++i)
            {
                const int t = b.start + i * E8;
                const int p = (i % 8 == 6) ? root + 1 : root;
                note (LowStrings, t, E8 - 50, p, vel (i % 2 == 0 ? 112 : 92, e));
                note (LowStrings, t, E8 - 50, p + 12, vel (i % 2 == 0 ? 100 : 84, e));
            }
            note (Tuba, b.start, b.length - 80, root, vel (104, e));
            // trombone stabs: power chord on 1, tritone on the last beat
            note (Trombones, b.start, E8 + 40, placeAbove (b.chord.root, 45), vel (120, e));
            note (Trombones, b.start, E8 + 40, placeAbove (b.chord.root, 45) + 7, vel (116, e));
            if (sec != SecIntro)
            {
                const int last = gt.back();
                note (Trombones, last, E8, placeAbove (b.chord.root, 45), vel (118, e));
                note (Trombones, last, E8, placeAbove (b.chord.root, 45) + 6, vel (118, e));   // the devil's interval
            }

            if (perc())
            {
                for (int beat = 0; beat < beats; ++beat)
                {
                    const int t = gt[(size_t) beat];
                    // snare: eighth + two sixteenths
                    note (Percussion, t, S16, perc::Snare, vel (beat == 0 ? 112 : 98, e));
                    note (Percussion, t + E8, S16, perc::Snare, vel (78, e));
                    note (Percussion, t + E8 + S16, S16, perc::Snare, vel (84, e));
                    if (beat % 2 == 0) note (Percussion, t, E8, perc::GranCassa, vel (116, e));
                    if (beat == beats - 1) { note (Percussion, t, S16, perc::TomLow, vel (110, e)); note (Percussion, t + E8, S16, perc::TomMid, vel (104, e)); note (Percussion, t + E8 + S16, S16, perc::TomHigh, vel (100, e)); }
                }
                note (Timpani, b.start, E8, timpTonic(), vel (124, e));
                note (Timpani, gt.back(), E8, placeAbove (6, 38), vel (114, e));   // tritone on the timpani
                if (b.inPhrase == 0 && sec != SecIntro) note (Percussion, b.start, kPPQ * 4, perc::TamTam, vel (106, e));
                if (b.inPhrase == 3) timpaniRoll (gt.back(), b.start + b.length - gt.back(), timpTonic(), 70, 122);
            }

            // choir: barked syllabic chant on repeated notes
            if (choir() && sec != SecB && sec != SecIntro)
            {
                int word = (lyricWord++ * 7 + b.phrase) % (int) (sizeof (kLatin) / sizeof (kLatin[0]));
                int syl = 0;
                const int center = placeAbove (b.chord.root, 50);
                for (int i = 0; i < beats * 2; ++i)
                {
                    if (i % 4 == 3) continue;   // breathe
                    if (! kLatin[word][syl]) { word = (word + 1) % (int) (sizeof (kLatin) / sizeof (kLatin[0])); syl = 0; }
                    const int t = b.start + i * E8;
                    const int p = (i % 4 == 2) ? center + 1 : center;
                    sing (t, E8 - 40, p, vel (i % 4 == 0 ? 124 : 114, e), kLatin[word][syl]);
                    sing (t, E8 - 40, p - 12, vel (i % 4 == 0 ? 120 : 110, e), kLatin[word][syl]);
                    ++syl;
                }
            }
        }

        // B: the Dies Irae, sung and played in octaves (F E F D E C D D in D minor)
        if (sec == SecB || sec == SecB2)
        {
            static const int dies[] = { 2, 1, 2, 0, 1, -1, 0, 0 };
            static const char* words[] = { "Di", "es", "i", "rae", "di", "es", "il", "la" };
            const int unit = kPPQ;   // quarter notes
            int t = pt;
            for (int rep = 0; rep < 2; ++rep)
                for (int i = 0; i < 8; ++i)
                {
                    const int len = i == 7 ? unit * 2 : unit;
                    const int pitch = stepPitch (dies[i], tonicMid);
                    if (t + len > pt + phraseTicks()) break;
                    note (Horns, t, len - 30, pitch, vel (116, e));
                    note (Horns, t, len - 30, pitch - 12, vel (108, e));
                    if (choir())
                    {
                        sing (t, len - 20, pitch, vel (120, e), words[i]);
                        sing (t, len - 20, pitch - 12, vel (118, e), words[i]);
                    }
                    if (rep == 1) note (Trumpets, t, len - 40, pitch + 12, vel (104, e));
                    t += len;
                }
        }
        else if (sec != SecIntro)
        {
            playMelody (Horns, theme, pt, tonicMid, 0, e, 0.9);
            if (sec == SecA3) playMelody (Trumpets, theme, pt, tonicMid, 0, e, 0.8, 0.9);
            if (sec == SecA2 || sec == SecA3) playMelody (HighStrings, theme, pt, tonicMid, 1, e, 0.95, 0.85);
        }
    }

    // ---------------- FANFARE: heroic relative major ----------------
    void fanfarePhrase (int sec, int pt, const std::vector<const Bar*>& pb, const Melody& theme, double e)
    {
        for (const Bar* bp : pb)
        {
            const Bar& b = *bp;
            const auto gt = b.groupTicks();
            const int root = placeAbove (b.chord.root, bassRoot);
            note (LowStrings, b.start, b.length - 60, root, vel (108, e));
            note (LowStrings, b.start, b.length - 60, root + 12, vel (100, e));
            note (Tuba, b.start, b.length - 60, root, vel (110, e));
            openFifths (Trombones, b, 45, vel (112, e), 0.94);
            triad (HighStrings, b, 62, vel (sec == SecIntro ? 80 : 94, e), 0.97);
            if (sec != SecIntro) triad (Horns, b, 53, vel (82, e), 0.9);
            if (perc())
            {
                note (Timpani, b.start, E8, timpRoot (b.chord), vel (122, e));
                note (Timpani, gt[2], E8, timpFifth(), vel (104, e));
                if (b.inPhrase == 1 || b.inPhrase == 3) timpaniRoll (b.start + b.length - kPPQ, kPPQ, timpTonic(), 64, 118);
                for (size_t g = 0; g < b.groups.size(); ++g)
                {
                    // military snare: quarter, two sixteenths + eighth
                    const int t = gt[g];
                    note (Percussion, t, S16, perc::Snare, vel (g == 0 ? 110 : 94, e));
                    if (g % 2 == 1) { note (Percussion, t + E8, S16, perc::Snare, vel (78, e)); note (Percussion, t + E8 + S16, S16, perc::Snare, vel (82, e)); }
                }
                note (Percussion, b.start, E8, perc::GranCassa, vel (118, e));
                if (b.inPhrase == 0 && sec != SecIntro) note (Percussion, b.start, kPPQ * 2, perc::Cymbal, vel (116, e));
            }
            if (choir() && (sec == SecA2 || sec == SecA3 || sec == SecB2)) choirPad (b, b.inPhrase % 2 ? "O" : "Ah", vel (100, e));
        }
        if (sec == SecIntro)
        {
            for (const Bar* b : pb) trumpetCalls (*b, theme, pt, e);   // fanfare calls only
            return;
        }
        playMelody (Trumpets, theme, pt, tonicMid, sec == SecB || sec == SecB2 ? 0 : 1, e, 0.85, 0.95);
        playMelody (Horns, theme, pt, tonicMid, 0, e, 0.9);
        if (sec == SecA3 || sec == SecA2) playMelody (HighStrings, theme, pt, tonicMid, 1, e, 0.95, 0.85);
        if (sec == SecA3 && choir()) singMelody (theme, pt, tonicMid, 0, e, false);
        if (sec != SecA) for (const Bar* b : pb) trumpetCalls (*b, theme, pt, e);
    }

    // ---------------- TENDER: rubato love theme ----------------
    void tenderPhrase (int sec, int pt, const std::vector<const Bar*>& pb, const Melody& theme, double e)
    {
        const double soft = e * 0.75;
        for (const Bar* bp : pb)
        {
            const Bar& b = *bp;
            const int root = placeAbove (b.chord.root, bassRoot + 7);
            note (LowStrings, b.start, b.length / 2 - 20, root, vel (84, soft));
            note (LowStrings, b.start + b.length / 2, b.length / 2 - 20, root + (b.inPhrase % 2 ? 7 : 12), vel (78, soft));
            triad (HighStrings, b, 57, vel (78, soft), 0.99);
            if (sec == SecA2 || sec == SecB2 || sec == SecA3) openFifths (Horns, b, 50, vel (70, soft), 0.95, false);
            if (choir() && sec == SecA3) choirPad (b, "U", vel (74, soft));
            if (perc() && sec == SecA3 && b.inPhrase == 0) timpaniRoll (b.start, kPPQ * 2, timpTonic(), 40, 76);
        }
        switch (sec)
        {
            case SecIntro: playMelody (Flute, theme, pt, tonicMid, 1, soft, 1.0, 0.7, 0); break;
            case SecA: playMelody (Oboe, theme, pt, tonicMid, 1, soft, 1.0); break;
            case SecA2:
                playMelody (HighStrings, theme, pt, tonicMid, 1, soft, 1.0);
                playMelody (Flute, theme, pt, tonicMid, 1, soft, 1.0, 0.75, 2);   // in thirds above
                break;
            case SecB: playMelody (Flute, theme, pt, tonicMid, 1, soft, 1.0); break;
            case SecB2: playMelody (Oboe, theme, pt, tonicMid, 1, soft, 1.0); playMelody (Horns, theme, pt, tonicMid, 0, soft, 1.0, 0.8); break;
            default:
                playMelody (HighStrings, theme, pt, tonicMid, 1, soft, 1.0);
                playMelody (Oboe, theme, pt, tonicMid, 1, soft, 1.0, 0.85);
                break;
        }
    }

    // ---------------- PYRE: funeral elegy ----------------
    void pyrePhrase (int sec, int pt, const std::vector<const Bar*>& pb, const Melody& theme, double e)
    {
        const double soft = e * 0.85;
        for (const Bar* bp : pb)
        {
            const Bar& b = *bp;
            const int root = placeAbove (b.chord.root, bassRoot);
            note (LowStrings, b.start, b.length - 30, root, vel (86, soft));
            note (LowStrings, b.start, b.length - 30, root + 12, vel (80, soft));
            note (Tuba, b.start, b.length - 40, root, vel (84, soft));
            triad (Trombones, b, 45, vel (88, soft), 0.98);
            if (sec != SecIntro) triad (HighStrings, b, 60, vel (76, soft), 0.99);
            if (choir() && (sec == SecA2 || sec == SecB2 || sec == SecA3)) choirPad (b, b.inPhrase % 2 ? "U" : "O", vel (90, soft));
            if (perc())
            {
                note (Percussion, b.start, kPPQ, perc::GranCassa, vel (84, soft));
                if (b.inPhrase == 0) note (Percussion, b.start, kPPQ * 4, perc::TamTam, vel (sec == SecA3 ? 104 : 86, soft));
                if (b.inPhrase == 3) timpaniRoll (b.start + kPPQ * 2, kPPQ * 2, timpTonic(), 40, 96);
            }
        }
        switch (sec)
        {
            case SecIntro: break;
            case SecA: if (choir()) singMelody (theme, pt, tonicMid, 0, soft, true); else playMelody (Horns, theme, pt, tonicMid, 0, soft, 1.0); break;
            case SecA2: playMelody (Horns, theme, pt, tonicMid, 0, soft, 1.0); break;
            case SecB: playMelody (Oboe, theme, pt, tonicMid, 0, soft, 1.0); break;
            case SecB2: playMelody (Oboe, theme, pt, tonicMid, 0, soft, 1.0); playMelody (HighStrings, theme, pt, tonicMid, 1, soft, 1.0, 0.8); break;
            default:
                playMelody (Horns, theme, pt, tonicMid, 0, soft, 1.0);
                if (choir()) singMelody (theme, pt, tonicMid, 0, soft, true);
                playMelody (HighStrings, theme, pt, tonicMid, 1, soft, 1.0, 0.85);
                break;
        }
    }

    // ---------------- BATTLE: 7/8 + 9/8 action ----------------
    void battlePhrase (int sec, int pt, const std::vector<const Bar*>& pb, const Melody& theme, double e)
    {
        for (const Bar* bp : pb)
        {
            const Bar& b = *bp;
            const auto gt = b.groupTicks();
            const int root = placeAbove (b.chord.root, bassRoot);
            // sixteenth-note ostinato in the low strings
            const int n16 = b.length / S16;
            for (int i = 0; i < n16; ++i)
            {
                const int t = b.start + i * S16;
                bool groupStart = false;
                for (int g : gt) if (g == t) groupStart = true;
                const int p = (i % 4 == 3 && ostinatoVariant != 1) ? root + 7 : (i % 8 == 5 && ostinatoVariant == 2 ? root + 3 : root);
                note (LowStrings, t, S16 - 20, p, vel (groupStart ? 122 : 92, e));
                if (groupStart) note (LowStrings, t, S16 - 20, p + 12, vel (110, e));
                if (sec != SecIntro && sec != SecA) note (HighStrings, t, S16 - 20, placeAbove (b.chord.root, 67) + (i % 2 ? 7 : 0), vel (groupStart ? 104 : 80, e));
            }
            // brass stabs on group starts
            for (size_t g = 0; g < gt.size(); ++g)
            {
                const int v = vel (g == 0 ? 124 : 114, e);
                openFifths (Trombones, b, 45, v, 0.0, false, gt[g], E8);
                note (Tuba, gt[g], E8, root, v);
                if (sec == SecBreak || sec == SecA3) openFifths (Horns, b, 55, v - 6, 0.0, false, gt[g], E8);
            }
            if (perc())
            {
                note (Percussion, b.start, E8, perc::GranCassa, vel (126, e));
                for (size_t g = 0; g < gt.size(); ++g)
                {
                    note (Timpani, gt[g], E8, g % 2 ? timpFifth() : timpRoot (b.chord), vel (g == 0 ? 124 : 110, e));
                    note (Percussion, gt[g], S16, g == 0 ? perc::SnareAccent : perc::Snare, vel (116, e));
                }
                // tom fill on the last group
                const int lg = gt.back();
                static const int toms[] = { perc::TomHigh, perc::TomMid, perc::TomLowMid, perc::TomLow, perc::TomLow, perc::TomLow };
                const int nf = (b.start + b.length - lg) / S16;
                if (e > 0.6 || b.inPhrase == 3)
                    for (int i = 0; i < nf; ++i) note (Percussion, lg + i * S16, S16, toms[std::min (i, 5)], vel (96 + i * 4, e));
                if (b.inPhrase == 0 && sec != SecIntro) note (Percussion, b.start, kPPQ * 2, perc::Cymbal, vel (116, e));
                if ((sec == SecA3 || sec == SecBreak) && b.inPhrase % 2 == 0) note (Percussion, b.start, E8, perc::AnvilHigh, vel (118, e));
            }
            if (choir() && (sec == SecBreak || sec == SecA3))
                for (size_t g = 0; g < gt.size(); ++g)
                    if (b.groups[g] == 3) { const int p = placeAbove (b.chord.root, 50); sing (gt[g], E8, p, vel (126, e), "Ha"); sing (gt[g], E8, p - 12, vel (124, e), "Ha"); }
        }
        if (sec == SecA || sec == SecA2 || sec == SecA3)
        {
            playMelody (Horns, theme, pt, tonicMid, 0, e, 0.85);
            if (sec != SecA) for (const Bar* b : pb) trumpetCalls (*b, theme, pt, e);
            if (sec == SecA3) playMelody (Trumpets, theme, pt, tonicMid, 0, e, 0.8, 0.9);
        }
        else if (sec == SecB || sec == SecB2)
        {
            playMelody (Horns, theme, pt, tonicMid, 0, e, 0.9);
            if (choir()) singMelody (theme, pt, tonicMid, 0, e, true);
        }
    }

    // =======================================================================
    // expression: CC7/CC11 at tick 0 (loop-safe), CC11 per phrase, CC1 swells per bar
    // =======================================================================
    void writeExpression()
    {
        for (int i = 0; i < NumInstruments; ++i)
        {
            if (tracks[(size_t) i].notes.empty()) continue;
            cc (i, 0, 7, 100);
            cc (i, 0, 11, 127);
            if (isModalInstrument (i)) continue;
            for (const auto& b : bars)
            {
                const int base = (int) std::lround (70 + 50 * b.energy);
                if (b.inPhrase == 0) cc (i, b.start, 11, std::min (127, base + 8));
                // swell into the middle of each bar, relax at its end
                cc (i, b.start, 1, std::min (127, base - 10));
                cc (i, b.start + b.length / 2, 1, std::min (127, base + 12));
                cc (i, b.start + b.length * 7 / 8, 1, std::min (127, base));
            }
        }
    }

    std::string summary() const
    {
        std::string metres;
        std::set<std::string> seen;
        for (const auto& m : def->cycle)
        {
            const std::string x = std::to_string (m.num) + "/" + std::to_string (m.den);
            if (seen.insert (x).second) metres += (metres.empty() ? "" : " + ") + x;
        }
        const double len = score.lengthSeconds();
        char buf[256];
        const int mins = (int) (len / 60.0);
        std::snprintf (buf, sizeof (buf), "%s | %s %s | %s | %d BPM%s | %d bars | %d:%04.1f",
                       styleName (s.style), keyName (key), modeName (mode), metres.c_str(), (int) std::lround (tempo),
                       accel ? " accel." : (rubato ? " rubato" : ""), score.numBars(), mins, len - mins * 60.0);
        return buf;
    }
};
} // namespace

GenResult compose (const GenSettings& settings)
{
    Composer c (settings);
    return c.run();
}

PhrasePart leitmotif (const GenSettings& settings, int which, int tonicMidi)
{
    Composer c (settings);
    return c.theme (which, tonicMidi);
}

PhrasePart scorePart (const GenSettings& settings, int instrument, int ticks)
{
    Composer c (settings);
    return c.part (instrument, std::max (kPPQ, ticks));
}

std::string suggestedFileName (const GenSettings& s, const GenResult& r)
{
    static const char* shortNames[] = { "Forge", "Wheel", "Wrath", "Fanfare", "Tender", "Pyre", "Battle" };
    std::string k = keyName (r.keyUsed);
    for (auto& ch : k) if (ch == '#') ch = 's';
    char buf[160];
    std::snprintf (buf, sizeof (buf), "Bardbarian_%s_%sm_%dbpm_s%u", shortNames[std::max (0, std::min (6, s.style))], k.c_str(),
                   (int) std::lround (r.tempoUsed), (unsigned) s.seed);
    return buf;
}

} // namespace bard
