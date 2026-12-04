#include "Generator.h"
#include "NameGenerator.h"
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
    //  key, scale (Theory::scales index), metre, BPM, progression,
    //  right hand mode / style / preset, left hand mode / style / preset, densities
    static const std::vector<SagaDefaults> d {
        { 7, 1, { 12, 8, 10 }, 128, "i i VII VI",  GenMode::Motif, 2, "Thunder Horns",     GenMode::Arp, 0,  "Thunder Low Strings", 0.6f, 0.55f },
        { 9, 1, { 4, 4 },      96,  "i VI VII i",  GenMode::Arp,   1, "Grinding Wheel",    GenMode::Arp, 4,  "Timpani & Gran Cassa", 0.7f, 0.45f },
        { 2, 3, { 4, 4, 3 },   100, "i II i II",   GenMode::Motif, 4, "Chant of Doom",     GenMode::Arp, 8,  "Doom Tuba",           0.55f, 0.5f },
        { 7, 1, { 4, 4 },      112, "III VII VI VII", GenMode::Motif, 3, "Heroic Fanfare", GenMode::Arp, 9,  "War Timpani",         0.6f, 0.5f },
        { 2, 2, { 4, 4 },      62,  "i IV i VII",  GenMode::Motif, 6, "Solo Oboe",         GenMode::Arp, 3,  "Full Strings",        0.35f, 0.3f },
        { 0, 1, { 4, 4 },      54,  "i iv i VI",   GenMode::Motif, 0, "Funeral Choir",     GenMode::Arp, 4,  "Pyre Chorale",        0.35f, 0.3f },
        { 4, 1, { 7, 8, 9 },   150, "i VI VII i",  GenMode::Arp,   10, "Battle Strings",   GenMode::Arp, 1,  "Battle Drums",        0.75f, 0.55f },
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
    if (! locked ("progression")) c.progression = Theory::parseProgression (d.progression);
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

juce::StringArray stylesFor (GenMode m) { return m == GenMode::Arp ? arpStyles() : motifStyles(); }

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

Clip generate (const Clip& context, const GenParams& p)
{
    Clip c = context;
    c.notes.clear();
    c.mode = p.mode;
    c.style = p.style;
    c.lengthBeats = juce::jlimit (1, 16, p.lengthBars) * c.beatsPerBar();
    c.grid = (p.mode == GenMode::Arp && p.style == Gallop) ? 1.0 / 3.0 : 0.25;

    if (p.mode == GenMode::Arp) writeArp (c, p);
    else writeMotif (c, p);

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
Clip generateLeftHand (const Clip& rightHand, const GenParams& p, int octavesBelow)
{
    Clip ctx = rightHand;
    ctx.notes.clear();
    ctx.rootOctave = juce::jlimit (1, 6, rightHand.rootOctave - octavesBelow);
    auto lp = p;
    lp.lengthBars = juce::jmax (1, (int) std::round (rightHand.lengthBeats / rightHand.beatsPerBar()));
    auto c = generate (ctx, lp);
    c.name = rightHand.name;
    c.grid = rightHand.grid;
    return c;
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
