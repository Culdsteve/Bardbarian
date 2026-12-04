#include "Theory.h"

namespace arp::Theory
{
const std::vector<ScaleDef>& scales()
{
    static const std::vector<ScaleDef> s {
        { "Major (Ionian)",     { 0, 2, 4, 5, 7, 9, 11 },  0.7f },
        { "Natural Minor",      { 0, 2, 3, 5, 7, 8, 10 }, -0.5f },
        { "Dorian",             { 0, 2, 3, 5, 7, 9, 10 }, -0.1f },
        { "Phrygian",           { 0, 1, 3, 5, 7, 8, 10 }, -0.8f },
        { "Lydian",             { 0, 2, 4, 6, 7, 9, 11 },  1.0f },
        { "Mixolydian",         { 0, 2, 4, 5, 7, 9, 10 },  0.4f },
        { "Aeolian b5 (Locrian #2)", { 0, 2, 3, 5, 6, 8, 10 }, -0.9f },
        { "Harmonic Minor",     { 0, 2, 3, 5, 7, 8, 11 }, -0.6f },
        { "Melodic Minor",      { 0, 2, 3, 5, 7, 9, 11 },  0.0f },
        { "Phrygian Dominant",  { 0, 1, 4, 5, 7, 8, 10 }, -0.4f },
        { "Hungarian Minor",    { 0, 2, 3, 6, 7, 8, 11 }, -0.7f },
        { "Double Harmonic",    { 0, 1, 4, 5, 7, 8, 11 }, -0.3f },
        { "Lydian Augmented",   { 0, 2, 4, 6, 8, 9, 11 },  0.9f },
        { "Major Pentatonic",   { 0, 2, 4, 7, 9 },         0.8f },
        { "Minor Pentatonic",   { 0, 3, 5, 7, 10 },       -0.3f },
        { "Egyptian (Suspended)", { 0, 2, 5, 7, 10 },      0.1f },
        { "Hirajoshi",          { 0, 2, 3, 7, 8 },        -0.5f },
        { "In Sen",             { 0, 1, 5, 7, 10 },       -0.6f },
        { "Yo",                 { 0, 2, 5, 7, 9 },         0.5f },
        { "Whole Tone",         { 0, 2, 4, 6, 8, 10 },     0.6f },
        { "Celtic (Hexatonic)", { 0, 2, 3, 5, 7, 10 },    -0.2f },
        { "Elven (Lydian b7)",  { 0, 2, 4, 6, 7, 9, 10 },  0.8f },
        { "Dragon (Neapolitan Minor)", { 0, 1, 3, 5, 7, 8, 11 }, -0.9f },
    };
    return s;
}

const std::vector<ChordDef>& chordTypes()
{
    static const std::vector<ChordDef> c {
        { "Single Note",   "",      { 0 } },
        { "Octave",        "oct",   { 0, 12 } },
        { "Double Octave", "2oct",  { 0, 12, 24 } },
        { "Power (5th)",   "5",     { 0, 7 } },
        { "Power + Oct",   "5+8",   { 0, 7, 12 } },
        { "Dyad m3",       "m3",    { 0, 3 } },
        { "Dyad M3",       "M3",    { 0, 4 } },
        { "Dyad 4th",      "4",     { 0, 5 } },
        { "Dyad m6",       "m6",    { 0, 8 } },
        { "Dyad M6",       "M6",    { 0, 9 } },
        { "Major",         "",      { 0, 4, 7 } },
        { "Minor",         "m",     { 0, 3, 7 } },
        { "Diminished",    "dim",   { 0, 3, 6 } },
        { "Augmented",     "aug",   { 0, 4, 8 } },
        { "Sus2",          "sus2",  { 0, 2, 7 } },
        { "Sus4",          "sus4",  { 0, 5, 7 } },
        { "Major 6",       "6",     { 0, 4, 7, 9 } },
        { "Minor 6",       "m6",    { 0, 3, 7, 9 } },
        { "Major 7",       "maj7",  { 0, 4, 7, 11 } },
        { "Minor 7",       "m7",    { 0, 3, 7, 10 } },
        { "Dominant 7",    "7",     { 0, 4, 7, 10 } },
        { "Half-Dim 7",    "m7b5",  { 0, 3, 6, 10 } },
        { "Dim 7",         "dim7",  { 0, 3, 6, 9 } },
        { "Minor-Major 7", "mMaj7", { 0, 3, 7, 11 } },
        { "Add9",          "add9",  { 0, 4, 7, 14 } },
        { "Minor Add9",    "madd9", { 0, 3, 7, 14 } },
        { "Major 9",       "maj9",  { 0, 4, 7, 11, 14 } },
        { "Minor 9",       "m9",    { 0, 3, 7, 10, 14 } },
        { "Dominant 9",    "9",     { 0, 4, 7, 10, 14 } },
        { "Major 6/9",     "6/9",   { 0, 4, 9, 14 } },
        { "7sus4",         "7sus4", { 0, 5, 7, 10 } },
        { "Lydian (maj7#11)", "maj7#11", { 0, 4, 7, 11, 18 } },
        { "Minor 11",      "m11",   { 0, 3, 7, 10, 14, 17 } },
        { "Quartal",       "q4",    { 0, 5, 10 } },
        { "Quartal Stack", "q4x4",  { 0, 5, 10, 15 } },
        { "Quintal",       "q5",    { 0, 7, 14 } },
        { "Cluster",       "cl",    { 0, 1, 2 } },
        { "Whole-tone Cluster", "wtc", { 0, 2, 4 } },
        { "Open 5th + 9",  "5add9", { 0, 7, 14 } },
        { "Spread Major",  "sp",    { 0, 7, 16 } },
        { "Spread Minor",  "spm",   { 0, 7, 15 } },
        { "Mystic (Scriabin)", "myst", { 0, 6, 10, 16, 21, 26 } },
        { "Elven Shimmer", "elf",   { 0, 7, 11, 14, 19 } },
    };
    return c;
}

const std::vector<TimeSig>& timeSigs()
{
    static const std::vector<TimeSig> t { {2,4},{3,4},{4,4},{5,4},{6,8},{7,8},{9,8},{12,8},{6,4},{7,4},{10,8},{12,8,10},{7,8,9},{4,4,3},{4,4,5},{4,4,6} };
    return t;
}

juce::StringArray keyNames()
{
    return { "C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B" };
}

juce::String noteName (int n)
{
    return keyNames()[((n % 12) + 12) % 12] + juce::String ((n / 12) - 1);
}

juce::String timeSigName (TimeSig s)
{
    auto one = [&s] (int n) { return juce::String (n) + "/" + juce::String (s.den); };
    return s.isPair() ? one (s.num) + "+" + one (s.num2) : one (s.num);
}

double beatsPerBar (TimeSig s) { return (double) (s.num + juce::jmax (0, s.num2)) * 4.0 / (double) s.den; }
double firstBarBeats (TimeSig s) { return (double) s.num * 4.0 / (double) s.den; }

std::vector<int> groupsInEighths (TimeSig s)
{
    // Stravinsky-style additive groupings: threes first, then twos (12/8 -> 3 3 2 2 2, 10/8 -> 3 3 2 2,
    // 7/8 -> 2 2 3 at the end like a limp, 9/8 -> 2 2 2 3); simple metres group in quarter notes.
    auto one = [&s] (int num)
    {
        std::vector<int> g;
        if (s.den == 8)
        {
            if (num == 6) return std::vector<int> { 3, 3 };
            if (num == 7) return std::vector<int> { 2, 2, 3 };
            if (num == 9) return std::vector<int> { 2, 2, 2, 3 };
            int rest = num, threes = num >= 10 ? 2 : (num % 2 == 1 ? 1 : 0);
            for (int i = 0; i < threes; ++i) { g.push_back (3); rest -= 3; }
            while (rest >= 2) { g.push_back (2); rest -= 2; }
            if (rest == 1) g.back() += 1;
            return g;
        }
        const int eighthsPerBeat = 8 / juce::jmax (1, s.den);
        for (int i = 0; i < num; ++i) g.push_back (juce::jmax (1, eighthsPerBeat));
        return g;
    };
    auto g = one (s.num);
    if (s.isPair()) { auto g2 = one (s.num2); g.insert (g.end(), g2.begin(), g2.end()); }
    return g;
}

static int floorDiv (int a, int b) { return (a >= 0) ? a / b : -((-a + b - 1) / b); }

int degreeToPitch (int rootMidi, const ScaleDef& scale, int degree)
{
    const int n = (int) scale.steps.size();
    const int oct = floorDiv (degree, n);
    const int idx = degree - oct * n;
    return rootMidi + oct * 12 + scale.steps[(size_t) idx];
}

int pitchToDegree (int rootMidi, const ScaleDef& scale, int pitch)
{
    const int n = (int) scale.steps.size();
    const int rel = pitch - rootMidi;
    const int oct = floorDiv (rel, 12);
    const int pc = rel - oct * 12;
    int best = 0, bestDist = 99;
    for (int i = 0; i <= n; ++i)
    {
        const int s = (i == n) ? 12 : scale.steps[(size_t) i];
        const int d = std::abs (s - pc);
        if (d < bestDist) { bestDist = d; best = i; }
    }
    return oct * n + best;
}

bool isInScale (int pitch, int key, const ScaleDef& scale)
{
    const int pc = (((pitch - key) % 12) + 12) % 12;
    for (auto s : scale.steps) if (s == pc) return true;
    return false;
}

int snapToScale (int pitch, int key, const ScaleDef& scale)
{
    if (isInScale (pitch, key, scale)) return pitch;
    for (int d = 1; d < 7; ++d)
    {
        if (isInScale (pitch - d, key, scale)) return pitch - d;
        if (isInScale (pitch + d, key, scale)) return pitch + d;
    }
    return pitch;
}

std::vector<int> parseProgression (const juce::String& text)
{
    std::vector<int> out;
    auto tokens = juce::StringArray::fromTokens (text.replaceCharacters ("-,|>", "    "), " ", "");
    tokens.removeEmptyStrings();
    static const char* romans[] = { "vii", "vi", "v", "iv", "iii", "ii", "i" };
    static const int romanVal[] = { 6, 5, 4, 3, 2, 1, 0 };
    for (auto t : tokens)
    {
        t = t.trim();
        if (t.isEmpty()) continue;
        if (t.containsOnly ("0123456789"))
        {
            out.push_back (juce::jlimit (0, 6, t.getIntValue() - 1));
            continue;
        }
        auto lower = t.toLowerCase().retainCharacters ("iv");
        for (int r = 0; r < 7; ++r)
            if (lower == romans[r]) { out.push_back (romanVal[r]); break; }
    }
    if (out.empty()) out.push_back (0);
    return out;
}

static juce::String roman (int d)
{
    static const char* r[] = { "I", "II", "III", "IV", "V", "VI", "VII" };
    return r[((d % 7) + 7) % 7];
}

std::vector<int> diatonicChord (const ScaleDef& scale, int degree, bool sevenths)
{
    std::vector<int> v;
    const int n = (int) scale.steps.size();
    if (n < 7)
    {
        // Pentatonic / hexatonic: stack every other degree, which yields open, modal sonorities.
        for (int i = 0; i < (sevenths ? 4 : 3); ++i)
            v.push_back (degreeToPitch (0, scale, degree + i * 2));
        return v;
    }
    for (int i = 0; i < (sevenths ? 4 : 3); ++i)
        v.push_back (degreeToPitch (0, scale, degree + i * 2));
    return v;
}

juce::String progressionToText (const std::vector<int>& degrees, const ScaleDef& scale)
{
    juce::StringArray parts;
    for (auto d : degrees)
    {
        auto c = diatonicChord (scale, d, false);
        const int third = c.size() > 1 ? c[1] - c[0] : 4;
        auto r = roman (d);
        parts.add (third == 3 ? r.toLowerCase() : r);
    }
    return parts.joinIntoString (" ");
}

juce::String diatonicChordName (int key, const ScaleDef& scale, int degree)
{
    auto c = diatonicChord (scale, degree, false);
    const int root = key + c[0];
    const int third = c.size() > 1 ? c[1] - c[0] : 4;
    const int fifth = c.size() > 2 ? c[2] - c[0] : 7;
    juce::String q;
    if (third == 3 && fifth == 6) q = "dim";
    else if (third == 4 && fifth == 8) q = "aug";
    else if (third == 3) q = "m";
    else if (third == 4) q = "";
    else if (third == 2) q = "sus2";
    else if (third == 5) q = "sus4";
    else q = "5";
    return keyNames()[((root % 12) + 12) % 12] + q;
}

juce::StringArray progressionPresets()
{
    return {
        "i i VII VI",        // barbarian march: modal minor, open fifths
        "i VI VII i",        // heroic return
        "i iv VI v",
        "i VII i VI",
        "i II i II",         // phrygian doom (bII)
        "III VII i i",       // relative-major lift then home
        "i VI III VII",      // epic minor
        "i iv v i",
        "I V vi IV",
        "I IV I V",
        "vi IV I V",
        "i VII VI VII",      // aeolian march
        "I II I II",         // lydian float
        "i ii i VII",
        "I iii IV iv",
        "i VI iv v",
        "I vi ii V",
        "i III VII iv",
        "I I IV IV",
        "i i VI VI",
        "I V IV V",
        "ii V I vi",
        "i v VI III",
        "I",                 // drone
    };
}
} // namespace arp::Theory
