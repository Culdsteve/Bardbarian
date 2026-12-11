#include "Generator.h"
#include "NameGenerator.h"
#include "ExtraModes.h"
#include "Composer.h"
#include "OrchestraEngine.h"

// Bardbarian arp & motif generator.
//
// The figures are written the way the Bardbarian composer writes its orchestral parts: modal minor,
// open fifths and octaves instead of thirds in the power material, additive metric groups
// (3+3+2+2+2 in 12/8) that carry marcato accents (velocity >= 112 triggers the brass "blat"),
// tritone stabs for villain material, and the public-domain Dies Irae. Two motif styles and one
// arp style are taken straight from Bardbarian's score composer: its leitmotifs and the ostinato
// it writes for the saga.

namespace arp::Generator
{
juce::StringArray sagaNames()
{
    juce::StringArray s;
    for (int i = 0; i < bard::NumStyles; ++i) s.add (bard::styleName (i));
    return s;
}

juce::String sagaDescription (int saga) { return bard::styleDescription (juce::jlimit (0, bard::NumStyles - 1, saga)); }

const SagaDefaults& sagaDefaults (int saga)
{
    //  key, scale (Theory::scales index), metre, BPM, progression, mode / style / preset, density
    static const std::vector<SagaDefaults> d {
        { 7, 1, { 12, 8, 10 }, 128, "i i VII VI",     GenMode::Motif, 2,  "Thunder Horns",  0.6f },
        { 9, 1, { 4, 4 },      96,  "i VI VII i",     GenMode::Arp,   1,  "Grinding Wheel", 0.7f },
        { 2, 3, { 4, 4, 3 },   100, "i II i II",      GenMode::Motif, 4,  "Chant of Doom",  0.55f },
        { 7, 1, { 4, 4 },      112, "III VII VI VII", GenMode::Motif, 3,  "Heroic Fanfare", 0.6f },
        { 2, 2, { 4, 4 },      62,  "i IV i VII",     GenMode::Motif, 6,  "Solo Oboe",      0.35f },
        { 0, 1, { 4, 4 },      54,  "i iv i VI",      GenMode::Motif, 0,  "Funeral Choir",  0.35f },
        { 4, 1, { 7, 8, 9 },   150, "i VI VII i",     GenMode::Arp,   10, "Battle Strings", 0.75f },
    };
    return d[(size_t) juce::jlimit (0, (int) d.size() - 1, saga)];
}

void applySaga (Clip& c, int saga, const std::function<bool (const juce::String&)>& isLocked)
{
    auto locked = [&isLocked] (const char* k) { return isLocked && isLocked (k); };
    const auto& d = sagaDefaults (saga);
    c.saga = juce::jlimit (0, bard::NumStyles - 1, saga);
    if (! locked ("key"))         c.key = d.key;
    if (! locked ("scale"))       c.scaleIndex = d.scaleIndex;
    if (! locked ("sig"))         c.sig = d.sig;
    if (! locked ("bpm"))         c.bpm = d.bpm;
    if (! locked ("progression")) c.progression = sectionProgression (Theory::parseProgression (d.progression), c.section);
}

// ============================================================================ song sections
juce::StringArray sectionNames()
{
    return { "Intro", "Verse", "Pre-Chorus", "Chorus", "Bridge", "Breakdown", "Build-Up", "Climax", "Ending" };
}

juce::String sectionDescription (int section)
{
    static const juce::StringArray d {
        "Intro: starts sparse and soft over a low tonic pedal, then grows into the figure",
        "Verse: the figure as written, at a steady mezzo-forte",
        "Pre-Chorus: thins out at the start, crescendos and ends on a rising pickup",
        "Chorus: denser, wider, louder, accents doubled an octave below",
        "Bridge: the harmony moves to the relative-major side (i -> VI), softer and more legato",
        "Breakdown: stripped back, low and sustained",
        "Build-Up: grows from almost nothing to fortissimo, ends in a hammering roll",
        "Climax: full density and range, everything marcato, top notes doubled an octave up",
        "Ending: the last bars thin out and broaden into a final fortissimo tonic chord",
    };
    return d[juce::jlimit (0, d.size() - 1, section)];
}

std::vector<int> sectionProgression (const std::vector<int>& base, int section)
{
    if (section != SectionBridge) return base;
    std::vector<int> out;
    for (auto d : base) out.push_back ((d + 5) % 7);   // i -> VI, VII -> V, VI -> IV ...
    return out;
}

std::vector<int> baseProgression (const std::vector<int>& prog, int section)
{
    if (section != SectionBridge) return prog;
    std::vector<int> out;
    for (auto d : prog) out.push_back ((d + 2) % 7);
    return out;
}

juce::StringArray arpStyles()
{
    return { "Gear Ostinato", "Hammer & Anvil", "Galloping Triplets", "Open Fifths", "Power Octaves", "Rising Siege",
             "Falling Doom", "Warpath", "Tritone Stabs", "Timpani Roll", "Battle Ostinato", "Score Ostinato" };
}

juce::StringArray motifStyles()
{
    return { "Leitmotif A (Score)", "Leitmotif B (Score)", "Horn Call", "Fanfare Call", "Barked Chant", "Dies Irae",
             "Love Theme", "Battle Cry" };
}

juce::StringArray stylesFor (GenMode m)
{
    switch (m)
    {
        case GenMode::Arp:    return arpStyles();
        case GenMode::Motif:  return motifStyles();
        case GenMode::Theme:  return ExtraModes::moodNames();
        case GenMode::Groove: return ExtraModes::grooveNames();
        case GenMode::Phrase: return ExtraModes::phraseNames();
    }
    return arpStyles();
}

GenMode randomMode (juce::Random& r)
{
    const float x = r.nextFloat();   // arps stay the most common, then motif / theme / phrase / groove
    return x < 0.36f ? GenMode::Arp : x < 0.56f ? GenMode::Motif : x < 0.74f ? GenMode::Theme : x < 0.88f ? GenMode::Phrase : GenMode::Groove;
}

juce::StringArray modeNames() { return { "Arpeggio", "Motif", "Theme", "Groove", "Phrase" }; }
juce::String modeShortName (GenMode m) { return juce::StringArray { "Arp", "Motif", "Theme", "Groove", "Phrase" }[(int) m]; }

int rangeOctaves (float r) { return juce::jlimit (1, 4, 1 + (int) std::round (juce::jlimit (0.0f, 1.0f, r) * 3.0f)); }

namespace
{
    enum ArpStyle { Gear = 0, Hammer, Gallop, OpenFifths, PowerOctaves, Rising, Falling, Warpath, Tritone, TimpRoll, BattleOst, ScoreOst };
    enum MotifStyle { LeitA = 0, LeitB, HornCall, FanfareCall, Chant, DiesIrae, LoveTheme, BattleCry };

    /** Metric group starts of one (pair) bar, in beats, plus the bar length. */
    struct Groups
    {
        std::vector<double> starts;   // beats from the bar start
        std::vector<double> lengths;
    };

    Groups groupsOf (const Clip& c)
    {
        Groups g;
        double t = 0;
        for (int e : Theory::groupsInEighths (c.sig))
        {
            g.starts.push_back (t);
            g.lengths.push_back (e * 0.5);
            t += e * 0.5;
        }
        return g;
    }

    /** Index of the group that contains `pos` (beats into the bar) and whether pos is its start. */
    int groupAt (const Groups& g, double pos, bool& isStart)
    {
        isStart = false;
        for (int i = (int) g.starts.size(); --i >= 0;)
            if (pos >= g.starts[(size_t) i] - 1.0e-6)
            {
                isStart = std::abs (pos - g.starts[(size_t) i]) < 1.0e-6;
                return i;
            }
        return 0;
    }

    std::vector<int> triad (const Clip& c, int degree) { return Theory::diatonicChord (c.scale(), degree, false); }

    /** Open-fifth pool (root, fifth, octaves), no thirds: the Bardbarian power sound. */
    std::vector<int> powerPool (const Clip& c, int degree, int base, int octaves)
    {
        const auto ch = triad (c, degree);
        const int root = ch[0], fifth = ch.size() > 2 ? ch[2] : ch[0] + 7;
        std::vector<int> pool;
        for (int o = 0; o <= octaves; ++o)
            for (int iv : { root, fifth })
            {
                int p = base + iv + 12 * o;
                if (p - base <= octaves * 12 + 7 && p >= 0 && p <= 127) pool.push_back (p);
            }
        std::sort (pool.begin(), pool.end());
        pool.erase (std::unique (pool.begin(), pool.end()), pool.end());
        return pool;
    }

    /** Triad pool spread over the octaves (for the scalar figures). */
    std::vector<int> chordPool (const Clip& c, int degree, int base, int octaves)
    {
        const auto ch = triad (c, degree);
        std::vector<int> pool;
        for (int o = 0; o < octaves; ++o)
            for (int iv : ch)
            {
                const int p = base + iv + 12 * o;
                if (p >= 0 && p <= 127) pool.push_back (p);
            }
        pool.push_back (base + ch[0] + 12 * octaves);
        std::sort (pool.begin(), pool.end());
        pool.erase (std::unique (pool.begin(), pool.end()), pool.end());
        return pool;
    }

    int lowestAbove (int pc, int lowest)   // first pitch with pitch class pc (relative to C) at or above `lowest`
    {
        return lowest + (((pc - lowest) % 12) + 12) % 12;
    }

    bard::GenSettings composerSettings (const Clip& c, const GenParams& p)
    {
        bard::GenSettings s;
        s.style = c.saga;
        s.key = c.key;
        const juce::String sc = c.scale().name;
        s.mode = sc == "Dorian" ? bard::ModeDorian : sc == "Phrygian" ? bard::ModePhrygian
               : sc == "Harmonic Minor" ? bard::ModeHarmonicMinor : bard::ModeAeolian;
        s.tempo = c.bpm;
        s.lengthSeconds = 90.0;
        s.seed = (uint32_t) (p.seed & 0xffffffff);
        s.intensity = 0.5f + 0.5f * juce::jlimit (0.0f, 1.0f, p.density);
        return s;
    }

    /** Notes taken from Bardbarian's score composer, fitted to the clip: same key, snapped to the
        clip's scale, moved into the hand's register, looped or cut to the clip length. */
    void fromComposer (Clip& c, const GenParams& p, bool theme, int which)
    {
        const auto s = composerSettings (c, p);
        const int ticks = (int) std::round (c.lengthBeats * bard::kPPQ);
        bard::PhrasePart part;
        if (theme) part = bard::leitmotif (s, which, c.rootMidi());
        else
        {
            static const int ostinatoInst[] = { bard::LowStrings, bard::LowStrings, bard::LowStrings, bard::LowStrings,
                                                bard::LowStrings, bard::Trombones, bard::HighStrings };
            part = bard::scorePart (s, ostinatoInst[juce::jlimit (0, 6, c.saga)], ticks);
            if (part.notes.empty()) part = bard::scorePart (s, bard::Tuba, ticks);
        }
        if (part.notes.empty() || part.lengthTicks <= 0) return;

        // move the part so its average pitch sits where the hand plays
        double avg = 0;
        for (auto& n : part.notes) avg += n.note;
        avg /= (double) part.notes.size();
        const int target = theme ? c.rootMidi() + 5 : c.rootMidi() - 7;
        const int shift = 12 * (int) std::round ((target - avg) / 12.0);

        juce::Random presence (p.seed * 7919 + 1);
        const float d = juce::jlimit (0.0f, 1.0f, p.density);
        const int octaves = rangeOctaves (p.range);
        const double len = (double) part.lengthTicks / bard::kPPQ;
        for (double offset = 0.0; offset < c.lengthBeats - 1.0e-6; offset += len)
            for (auto& e : part.notes)
            {
                const double start = offset + (double) e.tick / bard::kPPQ;
                if (start >= c.lengthBeats - 1.0e-6) continue;
                const bool accent = e.velocity >= 105;
                if (! accent && presence.nextFloat() > 0.35f + d * 0.9f) continue;   // sparser at low density
                Note n;
                n.pitch = juce::jlimit (0, 127, Theory::snapToScale (e.note + shift, c.key, c.scale()));
                n.start = start;
                n.length = juce::jmax (0.125, juce::jmin ((double) e.length / bard::kPPQ, c.lengthBeats - start));
                n.velocity = juce::jlimit (0.2f, 1.0f, (float) e.velocity / 127.0f);
                c.notes.push_back (n);
                if (octaves >= 3 && accent)   // wide range: thunder the accents an octave below
                {
                    Note lo = n;
                    lo.pitch -= 12;
                    lo.velocity *= 0.9f;
                    if (lo.pitch >= 0) c.notes.push_back (lo);
                }
            }
    }

    // ------------------------------------------------------------------ arps
    void writeArp (Clip& c, const GenParams& p)
    {
        juce::Random presence (p.seed * 7919 + 1), pitchR (p.seed * 104729 + 3), rhythmR (p.seed * 1299709 + 5);
        const float d = juce::jlimit (0.0f, 1.0f, p.density);
        const int octaves = rangeOctaves (p.range);
        const int base = c.rootMidi() - 12 - 12 * (octaves / 3);
        const int style = juce::jlimit (0, arpStyles().size() - 1, p.style);
        const auto groups = groupsOf (c);
        const double bpb = c.beatsPerBar();

        if (style == ScoreOst) { fromComposer (c, p, false, 0); return; }

        double step = 0.5;
        if (style == Gallop) step = 1.0 / 3.0;
        else if (style == TimpRoll || style == BattleOst || style == Warpath) step = d < 0.3f ? 0.5 : 0.25;
        else if (style == Rising || style == OpenFifths) step = d > 0.65f ? 0.25 : 0.5;

        const float keep = 0.35f + d * 0.75f;
        const double sustain = 0.55 + rhythmR.nextFloat() * 0.35;   // detached, marcato by default
        int stepIdx = 0, walk = 0;

        auto add = [&c] (int pitch, double start, double len, float vel)
        {
            if (pitch < 0 || pitch > 127 || start >= c.lengthBeats - 1.0e-9) return;
            Note n;
            n.pitch = pitch;
            n.start = start;
            n.length = juce::jmax (0.0625, len);
            n.velocity = juce::jlimit (0.15f, 1.0f, vel);
            c.notes.push_back (n);
        };

        for (double t = 0.0; t < c.lengthBeats - 1.0e-9; t += step, ++stepIdx)
        {
            const int bar = (int) std::floor ((t + 1.0e-9) / bpb);
            const double pos = t - bar * bpb;
            bool gStart = false;
            const int gi = groupAt (groups, pos, gStart);
            const int inGroup = (int) std::round ((pos - groups.starts[(size_t) gi]) / step);
            const bool downbeat = pos < 1.0e-6;
            const int deg = c.degreeAtBeat (t);
            const auto ch = triad (c, deg);
            const int root = lowestAbove (c.key + ch[0], base);
            const int fifth = root + (((ch.size() > 2 ? ch[2] : ch[0] + 7) - ch[0]) % 12 + 12) % 12;
            const float accentVel = downbeat ? 1.0f : 0.93f + pitchR.nextFloat() * 0.05f;
            const float weakVel = 0.6f + pitchR.nextFloat() * 0.12f;
            const float roll = presence.nextFloat();
            const bool kept = gStart || roll < keep;

            switch (style)
            {
                case Gear:
                {
                    // each metric group is one turn of the gear: low root, fifth, octave; odd groups turn back
                    const int g = (int) std::round (groups.lengths[(size_t) gi] / 0.5);
                    const int cell[3] = { root, fifth, root + 12 };
                    const int i = juce::jlimit (0, 2, inGroup);
                    const int pitch = (gi % 2 == 0) ? cell[i] : cell[juce::jlimit (0, 2, g - 1 - i)];
                    const int lift = octaves >= 3 && (bar % 2 == 1) ? 12 : 0;
                    if (kept) add (pitch + lift, t, step * sustain, gStart ? accentVel : weakVel);
                    if (d > 0.85f && ! gStart && presence.nextFloat() < (d - 0.85f) * 4.0f) add (pitch + lift, t + step * 0.5, step * 0.4, weakVel * 0.85f);
                    break;
                }
                case Hammer:
                {
                    // repeated hammer blows on the root; the group accents walk root - fifth - octave
                    static const int walkPat[] = { 0, 0, 1, 0, 2, 0, 1, 0 };
                    const int which = walkPat[gi % 8];
                    const int pitch = which == 0 ? root : which == 1 ? fifth : root + 12;
                    if (kept) add (gStart ? pitch : root, t, step * sustain, gStart ? accentVel : weakVel);
                    if (gStart && octaves >= 2) add (root - 12, t, step * 1.5, accentVel * 0.9f);
                    break;
                }
                case Gallop:
                {
                    // da-da-DUM: two short pickups then the accented beat
                    const int inBeat = stepIdx % 3;
                    if (inBeat == 0) add ((stepIdx / 3) % 2 == 0 ? root : (octaves >= 2 ? root + 12 : fifth), t, step * 1.6, gStart || downbeat ? accentVel : 0.84f);
                    else if (roll < keep + 0.2f) add (root, t, step * 0.55, weakVel * 0.9f);
                    break;
                }
                case OpenFifths:
                case Rising:
                case Falling:
                case Warpath:
                {
                    const auto pool = style == OpenFifths || style == Falling ? powerPool (c, deg, base, juce::jmax (1, octaves)) : chordPool (c, deg, base, octaves);
                    const int n = (int) pool.size();
                    const int s = stepIdx;
                    int idx = 0;
                    if (style == Rising) idx = s % n;
                    else if (style == Falling) idx = n - 1 - (s % n);
                    else { const int per = juce::jmax (1, 2 * (n - 1)); const int k = s % per; idx = k < n ? k : per - k; }
                    float v = gStart ? accentVel : weakVel;
                    if (style == Rising) v = juce::jlimit (0.5f, 1.0f, 0.55f + 0.45f * (float) (pos / bpb)) + (gStart ? 0.12f : 0.0f);
                    if (style == Falling) v = juce::jlimit (0.45f, 1.0f, 1.0f - 0.45f * (float) (pos / bpb));
                    if (kept) add (pool[(size_t) juce::jlimit (0, n - 1, idx)], t, step * (style == OpenFifths ? 0.9 : sustain), v);
                    break;
                }
                case PowerOctaves:
                {
                    const int pitch = (stepIdx % 2 == 0) ? root : root + 12;
                    if (kept) add (gStart && gi % 2 == 1 ? fifth : pitch, t, step * sustain, gStart ? accentVel : weakVel);
                    break;
                }
                case Tritone:
                {
                    // villain material: root + tritone stabs on the metric accents, syncopated extras
                    if (gStart || (roll < d * 0.35f && inGroup == 1))
                    {
                        const float v = gStart ? 1.0f : 0.88f;
                        add (root, t, 0.35, v);
                        add (root + 6, t, 0.35, v * 0.95f);
                        if (gStart && octaves >= 2) add (root - 12, t, 0.6, v);
                    }
                    break;
                }
                case TimpRoll:
                {
                    // quarter pulses, then a root / fifth-below roll that crescendos into the next downbeat
                    const double toNext = bpb - pos;
                    const double rollLen = d > 0.6f ? 2.0 : 1.0;
                    if (toNext <= rollLen + 1.0e-6)
                    {
                        const float v = juce::jlimit (0.4f, 0.95f, 0.45f + 0.5f * (float) (1.0 - toNext / rollLen));
                        add (stepIdx % 2 == 0 ? root : fifth - 12, t, step * 0.9, v);
                    }
                    else if (downbeat) add (root, t, 1.5, 1.0f);
                    else if (gStart && roll < keep) add (fifth - 12, t, 0.9, 0.8f);
                    break;
                }
                case BattleOst:
                {
                    // sixteenth-note string ostinato with neighbour motion around the chord root
                    static const int cellDeg[] = { 0, 0, 1, 0, 2, 0, 1, -1 };
                    const int rootDeg = Theory::pitchToDegree (c.rootMidi(), c.scale(), root);
                    const int pitch = Theory::degreeToPitch (c.rootMidi(), c.scale(), rootDeg + cellDeg[stepIdx % 8]);
                    if (kept) add (pitch + ((bar % 2 == 1 && octaves >= 3) ? 12 : 0), t, step * 0.8, gStart ? accentVel : weakVel);
                    break;
                }
                default: break;
            }
            juce::ignoreUnused (walk);
        }

        // thunder: a long low root on every bar for fuller density (as the cellos and basses would)
        if (d > 0.6f && style != TimpRoll && style != Tritone)
            for (int bar = 0; bar < c.numBars(); ++bar)
            {
                const double t = bar * bpb;
                if (presence.nextFloat() > d) continue;
                add (lowestAbove (c.key + triad (c, c.degreeAtBeat (t))[0], base - 12), t, Theory::firstBarBeats (c.sig) * 0.9, 0.75f);
            }
    }

    // ------------------------------------------------------------------ motifs
    void writeMotif (Clip& c, const GenParams& p)
    {
        const int style = juce::jlimit (0, motifStyles().size() - 1, p.style);
        if (style == LeitA || style == LeitB) { fromComposer (c, p, true, style == LeitB ? 1 : 0); return; }

        juce::Random presence (p.seed * 7919 + 1), pitchR (p.seed * 104729 + 3), rhythmR (p.seed * 1299709 + 5);
        const float d = juce::jlimit (0.0f, 1.0f, p.density);
        const int octaves = rangeOctaves (p.range);
        const auto& sc = c.scale();
        const int rootMidi = c.rootMidi();
        const int rootDeg = Theory::pitchToDegree (rootMidi, sc, rootMidi);
        const int n7 = (int) sc.steps.size();
        const auto groups = groupsOf (c);
        const double bpb = c.beatsPerBar();
        const double phraseLen = bpb * (bpb >= 6.0 ? 1.0 : 2.0);

        auto addDeg = [&] (int deg, double start, double len, float vel)
        {
            if (start >= c.lengthBeats - 1.0e-9) return;
            Note n;
            n.pitch = juce::jlimit (0, 127, Theory::degreeToPitch (rootMidi, sc, rootDeg + deg));
            n.start = start;
            n.length = juce::jmax (0.0625, juce::jmin (len, c.lengthBeats - start));
            n.velocity = juce::jlimit (0.2f, 1.0f, vel);
            c.notes.push_back (n);
            if (octaves >= 3 && vel >= 0.9f && n.pitch >= 12)   // wide range: double the accents below
            {
                Note lo = n;
                lo.pitch -= 12;
                lo.velocity *= 0.88f;
                c.notes.push_back (lo);
            }
        };
        auto chordDegNear = [&] (double t, int deg)   // nearest chord tone (scale degree) to `deg`
        {
            const auto ch = triad (c, c.degreeAtBeat (t));
            int best = deg, bestD = 99;
            for (int o = -2; o <= 2; ++o)
                for (int iv : ch)
                {
                    const int cand = Theory::pitchToDegree (rootMidi, sc, rootMidi + iv + 12 * o) - rootDeg;
                    if (std::abs (cand - deg) < bestD) { bestD = std::abs (cand - deg); best = cand; }
                }
            return best;
        };

        if (style == DiesIrae)
        {
            // public-domain plainchant: Di-es i-rae, di-es il-la, then a sequence of it a step lower
            static const int line[] = { 2, 1, 2, 0, 1, -1, 0, 0 };
            const double unit = c.bpm >= 110 ? 1.0 : (d > 0.6f ? 0.5 : 1.0);
            double t = 0;
            int phrase = 0;
            while (t < c.lengthBeats - 1.0e-6)
            {
                const int shift = (phrase % 2 == 0) ? 0 : -1;
                for (int i = 0; i < 8 && t < c.lengthBeats - 1.0e-6; ++i)
                {
                    const double len = i >= 6 ? unit * 1.5 : unit;
                    addDeg (line[i] + shift, t, len * 0.95, i == 0 || i == 3 ? 1.0f : 0.86f);
                    t += len;
                }
                t = std::ceil ((t - 1.0e-6) / (bpb >= 6 ? bpb : bpb)) * bpb;   // next phrase on a bar line
                ++phrase;
            }
            return;
        }

        // the other motifs walk scale-degree targets over rhythm cells that follow the metric groups
        double t = 0;
        int prev = 0, idx = 0;
        while (t < c.lengthBeats - 1.0e-6)
        {
            const int bar = (int) std::floor ((t + 1.0e-9) / bpb);
            const double pos = t - bar * bpb;
            bool gStart = false;
            const int gi = groupAt (groups, pos, gStart);
            const double gEnd = groups.starts[(size_t) gi] + groups.lengths[(size_t) gi];
            const double phrasePos = std::fmod (t, phraseLen) / phraseLen;
            const bool answer = ((int) std::floor (t / phraseLen)) % 2 == 1;
            double dur = gEnd - pos;
            int deg = prev;
            float vel = gStart ? 0.95f : 0.78f;

            switch (style)
            {
                case HornCall:
                {
                    // rising call in fourths and fifths, answered by a falling line home
                    static const int call[] = { 0, 4, 7, 6, 4, 7, 9, 7 };
                    static const int resp[] = { 7, 6, 4, 3, 1, 2, 0, 0 };
                    deg = (answer ? resp : call)[idx % 8];
                    if (d > 0.55f && gStart && groups.lengths[(size_t) gi] >= 1.5 && presence.nextFloat() < d)
                        dur = groups.lengths[(size_t) gi] * (2.0 / 3.0);   // dotted: long-short
                    break;
                }
                case FanfareCall:
                {
                    // triplet pickups into a long chord tone; heroic leaps
                    if (gStart && groups.lengths[(size_t) gi] >= 1.0 && presence.nextFloat() < 0.35f + d * 0.6f)
                    {
                        const int target = chordDegNear (t, answer ? 4 - (idx % 3) : 4 + (idx % 4));
                        for (int k = 0; k < 3; ++k) addDeg (target - 3 + k, t + k / 3.0 * 0.5, 0.15, 0.82f + k * 0.04f);
                        t += 0.5;
                        dur = juce::jmax (0.5, gEnd - (pos + 0.5));
                        deg = target;
                        vel = 1.0f;
                    }
                    else deg = chordDegNear (t, prev + (pitchR.nextBool() ? 2 : -2));
                    break;
                }
                case Chant:
                {
                    // barked syllables: repeated notes in a narrow range, every group start accented
                    if (! gStart || presence.nextFloat() < d * 0.8f) dur = juce::jmin (dur, 0.5);
                    if (pitchR.nextFloat() < 0.45f) deg = juce::jlimit (-1, 3, prev + (pitchR.nextBool() ? 1 : -1));
                    if (gStart && pos < 1.0e-6) deg = phrasePos > 0.7 ? 0 : deg;
                    vel = gStart ? 1.0f : 0.86f;
                    break;
                }
                case LoveTheme:
                {
                    // long stepwise notes in an arch, sighs at the ends of phrases
                    dur = juce::jmax (dur, d < 0.4f ? 2.0 : 1.0);
                    if (pos + dur > bpb) dur = bpb - pos;
                    const int peak = 4 + (int) std::round (octaves * 1.5);
                    const int target = (int) std::round (std::sin (phrasePos * juce::MathConstants<double>::pi) * peak);
                    deg = prev + juce::jlimit (-2, 2, target - prev);
                    if (gStart && pos < 1.0e-6) deg = chordDegNear (t, deg);
                    vel = gStart ? 0.8f : 0.66f;
                    break;
                }
                case BattleCry:
                default:
                {
                    // driving syncopated cry with fourth / fifth leaps, home at the end of every phrase
                    static const std::vector<std::vector<double>> cells { { 0.5, 0.5, 1.0 }, { 0.75, 0.25, 0.5, 0.5 }, { 0.5, 1.0, 0.5 }, { 1.5, 0.5 } };
                    const auto& cell = cells[(size_t) (rhythmR.nextInt ((int) cells.size()))];
                    dur = juce::jmin (cell[(size_t) (idx % (int) cell.size())], gEnd - pos);
                    const int leap = pitchR.nextFloat() < 0.4f ? (pitchR.nextBool() ? 3 : 4) : 1;
                    deg = prev + (pitchR.nextBool() ? leap : -leap);
                    if (phrasePos > 0.8) deg = 0;
                    deg = juce::jlimit (-2, n7 + 2, deg);
                    vel = gStart ? 1.0f : 0.84f;
                    break;
                }
            }
            if (gStart && style != LoveTheme && style != Chant) deg = chordDegNear (t, deg);
            const bool rest = ! gStart && presence.nextFloat() > 0.45f + d * 0.6f;
            if (! rest && dur > 1.0e-3) addDeg (deg, t, dur * (style == Chant ? 0.6 : 0.92), vel);
            prev = deg;
            ++idx;
            t += juce::jmax (0.125, dur);
        }
    }
}

namespace
{
    float ramp (double pos, float from, float to) { return from + (to - from) * (float) juce::jlimit (0.0, 1.0, pos); }

    bool onBarStart (const Clip& c, double beat)
    {
        const double bpb = c.beatsPerBar();
        const double inBar = std::fmod (beat, bpb);
        return inBar < 1.0e-6 || bpb - inBar < 1.0e-6;
    }

    /** Keeps each note with probability keep(pos), never the bar downbeats; seeded per note. */
    template <typename Fn>
    void thin (Clip& c, juce::int64 seed, Fn keep)
    {
        juce::Random r (seed * 6151 + 3);
        std::vector<Note> out;
        for (auto& n : c.notes)
        {
            const float roll = r.nextFloat();
            if (onBarStart (c, n.start) || roll < keep (n.start / juce::jmax (1.0e-6, c.lengthBeats))) out.push_back (n);
        }
        c.notes = out;
    }

    void clearFrom (Clip& c, double beat)
    {
        c.notes.erase (std::remove_if (c.notes.begin(), c.notes.end(), [beat] (const Note& n) { return n.start >= beat - 1.0e-9; }), c.notes.end());
        for (auto& n : c.notes) n.length = juce::jmin (n.length, juce::jmax (0.0625, beat - n.start));
    }

    int chordRootPitch (const Clip& c, double beat, int octaveShift = 0)
    {
        return Theory::degreeToPitch (c.rootMidi() + 12 * octaveShift, c.scale(), c.degreeAtBeat (beat + 1.0e-4));
    }

    void addOctaveDoubling (Clip& c, float minVel, int direction)
    {
        std::vector<Note> extra;
        int lo = 127, hi = 0;
        for (auto& n : c.notes) { lo = juce::jmin (lo, n.pitch); hi = juce::jmax (hi, n.pitch); }
        for (auto& n : c.notes)
        {
            if (n.velocity < minVel) continue;
            const int p = n.pitch + 12 * direction;
            if (p < 28 || p > 96) continue;
            if (direction > 0 && n.pitch < hi - 4) continue;   // only the top line goes up
            bool exists = false;
            for (auto& o : c.notes) if (o.pitch == p && std::abs (o.start - n.start) < 1.0e-6) { exists = true; break; }
            if (exists) continue;
            Note d = n;
            d.pitch = p;
            d.velocity = n.velocity * 0.9f;
            d.selected = false;
            extra.push_back (d);
        }
        c.notes.insert (c.notes.end(), extra.begin(), extra.end());
    }

    void shapeSection (Clip& c, const GenParams& p)
    {
        const int sec = juce::jlimit (0, (int) NumSections - 1, p.section);
        const double len = juce::jmax (1.0e-6, c.lengthBeats);
        const double bpb = c.beatsPerBar();
        const int bars = juce::jmax (1, (int) std::round (len / bpb));
        const auto& sc = c.scale();
        auto pos = [len] (const Note& n) { return n.start / len; };
        auto scaleVel = [&c] (auto fn) { for (auto& n : c.notes) n.velocity = juce::jlimit (0.12f, 1.0f, fn (n)); };

        switch (sec)
        {
            case SectionIntro:
            {
                thin (c, p.seed, [] (double x) { return ramp (x, 0.35f, 1.0f); });
                scaleVel ([&] (const Note& n) { return n.velocity * ramp (pos (n), 0.55f, 0.9f); });
                for (auto& n : c.notes) n.gate = juce::jmin (2.0f, n.gate * 1.15f);
                // a low tonic pedal under the first half
                for (int b = 0; b < juce::jmax (1, bars / 2); ++b)
                {
                    Note d;
                    d.pitch = c.rootMidi() - 12;
                    d.start = b * bpb;
                    d.length = bpb;
                    d.velocity = 0.42f + 0.06f * (float) b;
                    c.notes.push_back (d);
                }
                break;
            }
            case SectionVerse:
                scaleVel ([] (const Note& n) { return n.velocity * 0.88f; });
                break;
            case SectionPreChorus:
            {
                thin (c, p.seed, [] (double x) { return ramp (x, 0.5f, 1.0f); });
                scaleVel ([&] (const Note& n) { return n.velocity * ramp (pos (n), 0.68f, 1.0f); });
                // rising pickup into the next section over the last beat
                const double from = len - 1.0;
                clearFrom (c, from);
                const int top = c.rootMidi() + 12;
                const int topDeg = Theory::pitchToDegree (c.rootMidi(), sc, top);
                for (int k = 0; k < 4; ++k)
                {
                    Note d;
                    d.pitch = Theory::degreeToPitch (c.rootMidi(), sc, topDeg - 4 + k);
                    d.start = from + 0.25 * k;
                    d.length = 0.25;
                    d.velocity = 0.78f + 0.07f * (float) k;
                    c.notes.push_back (d);
                }
                break;
            }
            case SectionChorus:
                scaleVel ([] (const Note& n) { return n.velocity * 1.1f + 0.05f; });
                addOctaveDoubling (c, 0.9f, -1);
                break;
            case SectionBridge:
                scaleVel ([] (const Note& n) { return n.velocity * 0.8f; });
                for (auto& n : c.notes) n.gate = juce::jmin (2.0f, n.gate * 1.2f);
                break;
            case SectionBreakdown:
            {
                thin (c, p.seed, [] (double) { return 0.7f; });
                double mean = 0;
                for (auto& n : c.notes) mean += n.pitch;
                mean /= juce::jmax (1, (int) c.notes.size());
                const int shift = mean > c.rootMidi() + 3 ? -12 : 0;
                for (auto& n : c.notes)
                {
                    n.pitch = juce::jlimit (24, 108, n.pitch + shift);
                    n.velocity = juce::jlimit (0.12f, 1.0f, n.velocity * 0.62f);
                    n.gate = juce::jmin (2.0f, n.gate * 1.6f);
                }
                break;
            }
            case SectionBuildUp:
            {
                thin (c, p.seed, [] (double x) { return ramp (x, 0.25f, 1.0f); });
                scaleVel ([&] (const Note& n) { return ramp (pos (n), 0.5f, 1.0f) * (0.8f + 0.2f * n.velocity); });
                // the last bar hammers the chord root: eighths, then sixteenths, crescendo
                const double from = len - bpb;
                clearFrom (c, from);
                const int root = chordRootPitch (c, from);
                double t = from;
                while (t < len - 1.0e-6)
                {
                    const double x = (t - from) / bpb;
                    const double step = x < 0.5 ? 0.5 : 0.25;
                    Note d;
                    d.pitch = root;
                    d.start = t;
                    d.length = step * 0.9;
                    d.velocity = ramp (x, 0.7f, 1.0f);
                    c.notes.push_back (d);
                    if (x >= 0.5) { Note o = d; o.pitch = root - 12; o.velocity *= 0.9f; c.notes.push_back (o); }
                    t += step;
                }
                break;
            }
            case SectionClimax:
                scaleVel ([] (const Note& n) { return juce::jmax (0.88f, n.velocity * 1.15f); });
                addOctaveDoubling (c, 0.93f, -1);
                addOctaveDoubling (c, 0.93f, 1);
                break;
            case SectionEnding:
            {
                // broaden: the bar before the end thins and lengthens, then one final tonic chord
                const double last = len - bpb;
                thin (c, p.seed, [last, len, bpb] (double x) { return x * len < last - bpb ? 1.0f : 0.6f; });
                clearFrom (c, last);
                for (auto& n : c.notes)
                    if (n.start >= last - bpb) { n.gate = juce::jmin (2.0f, n.gate * 1.4f); n.velocity = juce::jmin (1.0f, n.velocity * 1.05f); }
                const int root = c.rootMidi();
                const int fifth = Theory::degreeToPitch (root, sc, 4);
                for (int pch : { root - 12, root, fifth, root + 12 })
                {
                    Note d;
                    d.pitch = pch;
                    d.start = last;
                    d.length = bpb;
                    d.velocity = 1.0f;
                    d.gate = 0.95f;
                    c.notes.push_back (d);
                }
                break;
            }
            default: break;
        }
        c.sortNotes();
    }
}

Clip generate (const Clip& context, const GenParams& p)
{
    Clip c = context;
    c.notes.clear();
    c.bass.clear();
    c.mode = p.mode;
    c.style = p.style;
    c.lengthBeats = juce::jlimit (1, 16, p.lengthBars) * c.beatsPerBar();
    c.grid = (p.mode == GenMode::Arp && p.style == Gallop) ? 1.0 / 3.0 : 0.25;

    // harmony of the section (the context may already carry a section's progression)
    const int sec = juce::jlimit (0, (int) NumSections - 1, p.section);
    c.progression = sectionProgression (baseProgression (context.progression, context.section), sec);
    c.section = sec;
    if (sec == SectionEnding && ! c.progression.empty())
    {
        std::vector<int> prog;
        for (int b = 0; b < c.numBars(); ++b) prog.push_back (c.progression[(size_t) b % c.progression.size()]);
        prog.back() = 0;   // finish on i
        c.progression = prog;
    }

    // how busy and wide the figure is in this section
    auto q = p;
    static const float densityMul[] = { 0.75f, 1.0f, 1.0f, 1.25f, 0.9f, 0.55f, 1.0f, 1.4f, 0.9f };
    static const float rangeAdd[]   = { -0.1f, 0.0f, 0.05f, 0.2f, 0.0f, -0.2f, 0.1f, 0.35f, 0.0f };
    q.density = juce::jlimit (0.05f, 1.0f, p.density * densityMul[sec] + (sec == SectionClimax ? 0.15f : 0.0f));
    q.range = juce::jlimit (0.0f, 1.0f, p.range + rangeAdd[sec]);

    switch (q.mode)
    {
        case GenMode::Arp:    writeArp (c, q); break;
        case GenMode::Motif:  writeMotif (c, q); break;
        case GenMode::Theme:  ExtraModes::writeTheme (c, q); break;
        case GenMode::Groove: ExtraModes::writeGroove (c, q); break;
        case GenMode::Phrase: ExtraModes::writePhrase (c, q); break;
    }

    c.clampToLength();
    shapeSection (c, q);
    c.clampToLength();
    juce::Random nameR (p.seed * 31 + 17);
    c.name = NameGenerator::generate (c, nameR);
    return c;
}

Clip variation (const Clip& src, juce::Random& rng)
{
    Clip c = src;
    std::vector<Note> out;
    const auto& sc = c.scale();
    const double g = c.grid > 0 ? c.grid : 0.25;
    const float intensity = 0.25f + rng.nextFloat() * 0.25f;

    for (auto n : src.notes)
    {
        n.selected = false;
        const float r = rng.nextFloat();
        if (r > intensity) { out.push_back (n); continue; }

        switch (rng.nextInt (6))
        {
            case 0: // neighbour tone
            {
                const int deg = Theory::pitchToDegree (c.rootMidi(), sc, n.pitch);
                n.pitch = Theory::degreeToPitch (c.rootMidi(), sc, deg + (rng.nextBool() ? 1 : -1));
                out.push_back (n);
                break;
            }
            case 1: // third/fifth leap
            {
                const int deg = Theory::pitchToDegree (c.rootMidi(), sc, n.pitch);
                n.pitch = Theory::degreeToPitch (c.rootMidi(), sc, deg + (rng.nextBool() ? 2 : -2) * (rng.nextBool() ? 1 : 2));
                out.push_back (n);
                break;
            }
            case 2: // split into two
            {
                if (n.length >= g * 2)
                {
                    Note a = n, b = n;
                    a.length = std::round (n.length / g / 2.0) * g;
                    b.start = n.start + a.length;
                    b.length = n.length - a.length;
                    const int deg = Theory::pitchToDegree (c.rootMidi(), sc, n.pitch);
                    b.pitch = Theory::degreeToPitch (c.rootMidi(), sc, deg + (rng.nextBool() ? 1 : -1));
                    b.velocity *= 0.85f;
                    out.push_back (a);
                    out.push_back (b);
                }
                else out.push_back (n);
                break;
            }
            case 3: // octave displacement
                n.pitch += rng.nextBool() ? 12 : -12;
                out.push_back (n);
                break;
            case 4: // rest (drop) — keep downbeats
                if (std::fmod (n.start, c.beatsPerBar()) < 1.0e-6) out.push_back (n);
                break;
            default: // rhythmic nudge on grid
                n.start = juce::jmax (0.0, n.start + (rng.nextBool() ? g : -g));
                out.push_back (n);
                break;
        }
    }
    c.notes = out;
    c.clampToLength();
    c.name = NameGenerator::generate (c, rng);
    return c;
}
std::vector<Note> makeBass (const Clip& c)
{
    std::vector<Note> out;
    if (c.lengthBeats <= 0) return out;
    const auto& sc = c.scale();
    const double bpb = c.beatsPerBar();
    // the pulse the bass can land on: dotted quarter in compound metres, else the beat
    const double pulse = (c.sig.den == 8 && c.sig.num % 3 == 0) ? 1.5 : (c.sig.den == 8 ? 1.0 : 4.0 / juce::jmax (1, c.sig.den));
    int lowestMelody = 127;
    for (auto& n : c.notes) lowestMelody = juce::jmin (lowestMelody, n.pitch);
    const int ceiling = juce::jlimit (40, 55, lowestMelody - 3);   // keep the bass under the melody

    auto fold = [ceiling] (int p)
    {
        while (p > ceiling) p -= 12;
        while (p < 28) p += 12;
        return p;
    };

    for (int bar = 0; bar < c.numBars(); ++bar)
    {
        const double b0 = bar * bpb, b1 = juce::jmin (c.lengthBeats, b0 + bpb);
        if (b1 <= b0 + 1.0e-9) break;
        const int deg = c.degreeAtBeat (b0 + 1.0e-3);
        const int rootP = Theory::degreeToPitch (c.rootMidi(), sc, deg);
        const int root = fold (rootP - 24);
        const int fifth = root + (Theory::degreeToPitch (c.rootMidi(), sc, deg + 4) - rootP);
        const int octave = root + 12 <= ceiling + 7 ? root + 12 : fifth;

        float velSum = 0; int velN = 0;
        std::vector<double> onsets { b0 };
        for (double t = b0 + pulse; t < b1 - 1.0e-6; t += pulse)
            for (auto& n : c.notes)
                if (n.start >= t - 0.02 && n.start < t + pulse * 0.5) { onsets.push_back (t); break; }
        for (auto& n : c.notes)
            if (n.start >= b0 - 1.0e-9 && n.start < b1 - 1.0e-9) { velSum += n.velocity; ++velN; }
        const float vel = juce::jlimit (0.3f, 0.95f, (velN > 0 ? velSum / (float) velN : 0.6f) * 0.92f);

        for (size_t i = 0; i < onsets.size(); ++i)
        {
            Note n;
            n.start = onsets[i];
            const double next = i + 1 < onsets.size() ? onsets[i + 1] : b1;
            n.length = juce::jmax (1.0 / 16.0, (next - n.start) * 0.95);
            n.pitch = i == 0 ? root : (i % 2 == 1 ? fifth : (i % 4 == 2 ? octave : root));
            n.pitch = juce::jlimit (0, 127, n.pitch);
            n.velocity = juce::jlimit (0.2f, 1.0f, i == 0 ? vel + 0.05f : vel - 0.06f);
            out.push_back (n);
        }
    }
    return out;
}

std::vector<Note> makeDrums (const Clip& c, juce::int64 seed)
{
    namespace pk = bard::perc;
    std::vector<Note> out;
    if (c.lengthBeats <= 0) return out;
    juce::Random rnd (seed * 7919 + 1234);
    const double bpb = c.beatsPerBar();
    const int bars = c.numBars();
    const int saga = juce::jlimit (0, 6, c.saga);
    const int sec = c.section;

    // metric group starts of one (pair) bar, in beats
    std::vector<double> groups;
    {
        double t = 0;
        for (int g : Theory::groupsInEighths (c.sig)) { groups.push_back (t); t += g * 0.5; }
        if (groups.empty()) groups.push_back (0.0);
    }
    const int G = (int) groups.size();

    // the melody: how busy it is, and its strong onsets (accents / group starts)
    const double melodyRate = (double) c.notes.size() / juce::jmax (1.0, c.lengthBeats);
    const bool sparse = melodyRate < 0.75;
    std::vector<Note> strong;
    {
        double lastStart = -1.0;
        for (auto& n : c.notes)
        {
            if (std::abs (n.start - lastStart) < 1.0e-6) continue;   // one per chord
            lastStart = n.start;
            const double inBar = std::fmod (n.start, bpb);
            bool onGroup = false;
            for (auto gs : groups) onGroup |= std::abs (inBar - gs) < 0.02;
            if (n.velocity >= 0.78f || onGroup) strong.push_back (n);
        }
    }
    auto tomForPitch = [] (int p) { return p < 55 ? pk::TomLow : p < 62 ? pk::TomLowMid : p < 69 ? pk::TomMid : pk::TomHigh; };

    for (int bar = 0; bar < bars; ++bar)
    {
        const double b0 = bar * bpb, b1 = juce::jmin (c.lengthBeats, b0 + bpb);
        if (b1 <= b0 + 1.0e-9) break;
        const float progress = bars > 1 ? (float) bar / (float) (bars - 1) : 1.0f;
        const bool lastBar = bar == bars - 1;
        std::vector<Note> hits;
        auto hit = [&] (int key, double at, float vel, double len = 0.5)
        {
            if (at < b0 - 1.0e-9 || at >= b1 - 1.0e-9) return;
            Note n;
            n.pitch = key; n.start = at; n.length = juce::jmax (1.0 / 16.0, juce::jmin (len, c.lengthBeats - at));
            n.velocity = juce::jlimit (0.08f, 1.0f, vel + (rnd.nextFloat() - 0.5f) * 0.06f);
            hits.push_back (n);
        };
        auto tomsOnMelody = [&] (float vel)
        {
            for (auto& n : strong)
                if (n.start >= b0 - 1.0e-9 && n.start < b1 - 1.0e-9) hit (tomForPitch (n.pitch), n.start, vel * (0.75f + 0.3f * n.velocity));
        };

        // ---------------- the saga's groove
        if (sec == SectionEnding && lastBar) { /* only the final hit, below */ }
        else if (sec == SectionBuildUp)
        {
            // a snare roll that gets denser and louder towards the end of the clip
            const double step = progress < 0.25f ? 1.0 : progress < 0.5f ? 0.5 : progress < 0.8f ? 0.25 : 0.125;
            int k = 0;
            for (double t = b0; t < b1 - 1.0e-6; t += step, ++k)
            {
                const float within = (float) ((t - b0) / (b1 - b0));
                const float v = 0.3f + 0.65f * ((float) bar + within) / (float) bars;
                hit (k == 0 ? pk::SnareAccent : pk::Snare, t, v, step);
            }
            hit (pk::GranCassa, b0, 0.45f + 0.5f * progress);
            if (lastBar) hit (pk::Cymbal, b1 - 0.5, 0.9f);
        }
        else if (sec == SectionBreakdown)
        {
            // almost silent: a soft gran cassa every other bar, a faint tam-tam at the start
            if (bar % 2 == 0) hit (pk::GranCassa, b0, 0.32f, 2.0);
            if (bar == 0) hit (pk::TamTam, b0, 0.22f, 4.0);
        }
        else
        {
            for (int gi = 0; gi < G; ++gi)
            {
                const double gs = b0 + groups[(size_t) gi];
                const double ge = b0 + (gi + 1 < G ? groups[(size_t) gi + 1] : bpb);
                const bool down = gi == 0;
                switch (saga)
                {
                    case 0:   // Forge March: gran cassa + tenor drum on the groups, snare pick-ups, anvil hammer
                        if (gi % 2 == 0) hit (pk::GranCassa, gs, down ? 0.9f : 0.72f);
                        hit (pk::TenorDrum, gs, down ? 0.75f : 0.6f);
                        if (ge - gs >= 1.0 - 1.0e-6) { hit (pk::Snare, ge - 0.5, 0.42f); hit (pk::Snare, ge - 0.25, 0.5f); }
                        if (gi == G - 1) hit (pk::AnvilLow, gs, 0.6f);
                        break;
                    case 1:   // Wheel of Toil: driving anvil ostinato over gran cassa
                        for (double t = gs; t < ge - 1.0e-6; t += 0.5)
                            hit (t == gs ? pk::AnvilHigh : pk::AnvilLow, t, t == gs ? 0.7f : 0.45f, 0.25);
                        if (gi == 0 || gi == G / 2) hit (pk::GranCassa, gs, 0.82f);
                        break;
                    case 2:   // Riders of Wrath: slow doom
                        if (down) { hit (pk::GranCassa, gs, 0.92f, 2.0); if (bar % 2 == 0) hit (pk::TamTam, gs, 0.55f, 4.0); }
                        else if (gi == G / 2) hit (pk::GranCassa, gs, 0.7f, 2.0);
                        if (gi == G - 1) hit (pk::TomLow, gs, 0.62f);
                        break;
                    case 3:   // Steel Fanfare: snare rolls into the downbeats, cymbal crashes
                        if (down) { hit (pk::GranCassa, gs, 0.88f); if (bar % 2 == 0) hit (pk::Cymbal, gs, 0.7f, 2.0); }
                        else hit (gi % 2 == 1 ? pk::TomMid : pk::TomHigh, gs, 0.6f);
                        if (gi == G - 1)
                            for (double t = gs; t < ge - 1.0e-6; t += 0.125)
                                hit (pk::Snare, t, 0.35f + 0.4f * (float) ((t - gs) / juce::jmax (0.125, ge - gs)), 0.125);
                        break;
                    case 4:   // Tender Oath: very soft, sparse low tom
                        if (down) hit (pk::TomLow, gs, 0.3f, 1.0);
                        else if (gi == G / 2 && rnd.nextFloat() < 0.5f) hit (pk::TomLow, gs, 0.22f, 1.0);
                        break;
                    case 5:   // Funeral Pyre: funeral toll
                        if (down) { hit (pk::GranCassa, gs, 0.8f, 2.0); if (bar % 2 == 0) hit (pk::TamTam, gs, 0.5f, 4.0); }
                        else if (gi == G / 2) hit (pk::TomLow, gs, 0.4f, 1.0);
                        break;
                    default:  // Hyborian Battle: taiko toms on the melody, accented snares
                        hit (pk::GranCassa, gs, down ? 0.92f : 0.7f);
                        if (gi % 2 == 1) hit (pk::SnareAccent, gs, 0.72f);
                        break;
                }
            }
            if (saga == 6) tomsOnMelody (0.7f);
            else if (saga != 4 && saga != 5) tomsOnMelody (0.42f);   // toms follow the melody's strong onsets

            // ---------------- section shaping
            if (sec == SectionChorus || sec == SectionClimax)
            {
                for (double t = b0; t < b1 - 1.0e-6; t += 0.5) hit (pk::Snare, t, 0.38f, 0.25);
                hit (pk::Cymbal, b0, 0.72f, 2.0);
            }
            if (sec == SectionClimax) tomsOnMelody (0.85f);
            if (sec == SectionBridge)   // half time: only the downbeat and the middle group
                hits.erase (std::remove_if (hits.begin(), hits.end(), [&] (const Note& n)
                {
                    const double in = n.start - b0;
                    return std::abs (in) > 1.0e-6 && std::abs (in - groups[(size_t) (G / 2)]) > 1.0e-6;
                }), hits.end());
            if (sparse && sec != SectionClimax)   // a sparse melody thins the groove
                hits.erase (std::remove_if (hits.begin(), hits.end(), [&] (const Note& n)
                {
                    return n.velocity < 0.5f && std::abs (n.start - b0) > 1.0e-6 && rnd.nextFloat() < 0.5f;
                }), hits.end());
            if (sec == SectionPreChorus && lastBar)
            {
                // tom fill over the last group: high to low in sixteenths
                const double fs = b0 + groups.back();
                hits.erase (std::remove_if (hits.begin(), hits.end(), [fs] (const Note& n) { return n.start >= fs - 1.0e-6; }), hits.end());
                static const int fill[] = { pk::TomHigh, pk::TomHigh, pk::TomMid, pk::TomMid, pk::TomLowMid, pk::TomLowMid, pk::TomLow, pk::TomLow };
                int k = 0;
                for (double t = fs; t < b1 - 1.0e-6; t += 0.25, ++k) hit (fill[juce::jmin (7, k)], t, 0.55f + 0.04f * (float) k, 0.25);
            }
            if (sec == SectionIntro)   // starts sparse, crescendos
            {
                const float scale = 0.4f + 0.6f * progress;
                if (progress < 0.5f)
                    hits.erase (std::remove_if (hits.begin(), hits.end(), [&] (const Note& n)
                    {
                        return n.pitch != pk::GranCassa && n.pitch != pk::TomLow && n.pitch != pk::TamTam;
                    }), hits.end());
                for (auto& n : hits) n.velocity = juce::jlimit (0.08f, 1.0f, n.velocity * scale);
            }
            if (sec == SectionEnding)   // winding down before the final hit
                for (auto& n : hits) n.velocity *= 0.85f;
        }

        if (sec == SectionEnding && lastBar)
        {
            // one huge final hit with the held final chord: gran cassa + cymbal + tam-tam
            double at = b0;
            for (auto& n : c.notes) if (n.start >= b0 - 1.0e-9 && n.start < b1 - 1.0e-9) at = juce::jmax (at, n.start);
            hit (pk::GranCassa, at, 1.0f, b1 - at);
            hit (pk::Cymbal, at, 1.0f, b1 - at);
            hit (pk::TamTam, at, 1.0f, b1 - at);
            for (auto& n : hits) n.velocity = 1.0f;
        }
        out.insert (out.end(), hits.begin(), hits.end());
    }

    // one hit per drum and time (the loudest wins)
    std::stable_sort (out.begin(), out.end(), [] (const Note& a, const Note& b)
    {
        return a.start < b.start - 1.0e-9 || (std::abs (a.start - b.start) <= 1.0e-9 && (a.pitch < b.pitch || (a.pitch == b.pitch && a.velocity > b.velocity)));
    });
    out.erase (std::unique (out.begin(), out.end(), [] (const Note& a, const Note& b)
    {
        return a.pitch == b.pitch && std::abs (a.start - b.start) <= 1.0e-9;
    }), out.end());
    return out;
}

void applyRests (Clip& c, float amount, juce::int64 seed)
{
    amount = juce::jlimit (0.0f, 1.0f, amount);
    if (amount <= 0.0f || c.notes.empty()) return;
    c.sortNotes();
    juce::Random r (seed * 4093 + 77);
    std::vector<Note> kept;
    const float threshold = amount * 0.8f;     // 100 % still leaves about a fifth of the notes
    for (size_t i = 0; i < c.notes.size(); ++i)
    {
        const float roll = r.nextFloat();      // one roll per note: monotonic in `amount`
        if (i == 0 || roll >= threshold) kept.push_back (c.notes[i]);
    }
    c.notes = kept;
}

void applyLoopEnd (Clip& c, double beats)
{
    if (beats <= 1.0e-9) return;
    const double cut = c.lengthBeats - beats;
    c.notes.erase (std::remove_if (c.notes.begin(), c.notes.end(), [cut] (const Note& n) { return n.start >= cut - 1.0e-9; }),
                   c.notes.end());
}
} // namespace arp::Generator
