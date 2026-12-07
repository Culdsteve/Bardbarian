#include "Orchestrator.h"
#include "OrchestraEngine.h"
#include <map>

namespace arp::Orchestrator
{
namespace perc = bard::perc;
// ============================================================================ names & routing
juce::StringArray sectionNames() { return { "Strings", "Woodwinds", "Brass", "Drums" }; }

juce::StringArray styleNames (int section)
{
    switch (section)
    {
        case SecStrings:   return { "Arco Legato", "Spiccato", "Pizzicato", "Tremolo" };
        case SecWoodwinds: return { "Legato Phrasing", "Staccato", "Trills & Ornaments" };
        case SecBrass:     return { "Fanfare", "Legato Swells", "Marcato Stabs" };
        case SecDrums:     return { "Battle Groove", "Rolls: Note Repeat", "Rolls: Held + CC1 Swell" };
        default:           return {};
    }
}

juce::String styleDescription (int section, int style)
{
    static const char* text[NumOrchSections][4] = {
        { "Bowed counter-line and low-string pedal: overlapping legato notes, delayed pitch-bend vibrato, "
          "portamento slides, CC1 phrase arcs, CC74 bow bite, bow-change gaps every two bars and after leaps",
          "Driving eighth-note ostinato: notes 15-30% of the step, velocity 95-120 with accents, CC74 bite on every stroke",
          "Plucked chords: fixed 50 ms notes, CC1 at zero (no swells), +/-10 ms micro-timing across the chord",
          "Measured tremolo in 32nds with an fp-crescendo CC1 curve every bar" },
        { "Flute doubles the melody an octave up, oboe sustains an inner line: monophonic legato, breaths every "
          "two bars and after wide leaps, fast CC2 / CC11 swells, accents on upward leaps, delayed vibrato",
          "Tongued staccato: notes 25-35% of the step, long notes re-tongued in eighths, CC2 tonguing spikes, offbeat oboe",
          "Melody with trills on long notes, grace notes before upward leaps and a turn into the next note" },
        { "Trumpets carry the melody, horns the harmony, low brass stabs and pedals: note-ons pushed 15-40 ms "
          "early, high velocities with a steep CC1 bloom",
          "Chord pads that swell: CC1 + CC11 arcs that peak mid-note and taper before the note-off, legato overlaps",
          "Short marcato chords on every metric group (velocity 112-127, CC1 snap) with triplet pickups" },
        { "Gran cassa, snare backbeats with ghost notes, taiko toms, timpani on root and fifth, crashes. Left / right "
          "hands alternate velocity",
          "Timpani, snare and cymbal rolls as note-repeat streams with crescendo velocity curves into the downbeats",
          "The same rolls as single held notes with a CC1 swell (for roll patches); Bardbarian plays them as rolls" },
    };
    if (section < 0 || section >= NumOrchSections || style < 0 || style >= styleNames (section).size()) return {};
    return text[section][style];
}

std::vector<int> instrumentsOf (int section)
{
    switch (section)
    {
        case SecStrings:   return { bard::HighStrings, bard::LowStrings };
        case SecWoodwinds: return { bard::Flute, bard::Oboe };
        case SecBrass:     return { bard::Horns, bard::Trumpets, bard::Trombones, bard::Tuba };
        case SecDrums:     return { bard::Timpani, bard::Percussion };
        default:           return {};
    }
}

int channelFor (int inst)
{
    switch (inst)
    {
        case bard::HighStrings: return 2;
        case bard::LowStrings:  return 3;
        case bard::Flute:       return 4;
        case bard::Oboe:        return 5;
        case bard::Horns:       return 6;
        case bard::Trumpets:    return 7;
        case bard::Trombones:   return 8;
        case bard::Tuba:        return 9;
        case bard::Percussion:  return 10;
        case bard::Timpani:     return 11;
        default:                return 12;   // choir is not used by the parts
    }
}

int instrumentForChannel (int ch)
{
    for (int i = 0; i < bard::NumInstruments; ++i)
        if (i != bard::Choir && channelFor (i) == ch) return i;
    return -1;
}

bool isDrum (int inst) { return inst == bard::Timpani || inst == bard::Percussion; }

int gmProgram (int inst)
{
    switch (inst)
    {
        case bard::HighStrings: return 48;   // String Ensemble 1
        case bard::LowStrings:  return 42;   // Cello
        case bard::Flute:       return 73;
        case bard::Oboe:        return 68;
        case bard::Horns:       return 60;
        case bard::Trumpets:    return 56;
        case bard::Trombones:   return 57;
        case bard::Tuba:        return 58;
        case bard::Timpani:     return 47;
        default:                return -1;
    }
}

// ============================================================================ performance builder
namespace
{
constexpr double kPi = 3.14159265358979323846;

/** Controller lanes of one instrument, sampled every ~8 ms (in beats). Values: CC 0..127, bend in semitones. */
struct Lanes
{
    enum { CC1, CC11, CC2, CC74, Bend, Num };
    double step = 0.02;
    std::array<std::vector<float>, Num> v;
    std::array<bool, Num> used {};

    void init (double lengthBeats, double stepBeats, const std::array<float, Num>& base)
    {
        step = stepBeats;
        const size_t n = (size_t) std::ceil (lengthBeats / step) + 1;
        for (int k = 0; k < Num; ++k) v[(size_t) k].assign (n, base[(size_t) k]);
    }
    int index (double beat) const { return juce::jlimit (0, (int) v[0].size() - 1, (int) std::floor (beat / step + 0.5)); }
    int count() const { return (int) v[0].size(); }
};

struct Builder
{
    const Clip& c;
    juce::Random r;
    double L = 16, bpb = 4, bpm = 120;
    int root = 60, bars = 4;
    std::vector<double> groups;            // metric group starts inside one (pair) bar, in beats
    std::vector<Note> mono;                // the melody, one note per onset (the top one)
    std::vector<PartNote> notes;
    std::map<int, Lanes> lanes;

    Builder (const Clip& clip, int section, int style) : c (clip)
    {
        L = juce::jmax (0.25, c.lengthBeats);
        bpb = juce::jmax (0.25, c.beatsPerBar());
        bpm = juce::jlimit (20.0, 400.0, c.bpm);
        root = c.rootMidi();
        bars = c.numBars();
        double g = 0;
        for (int e : Theory::groupsInEighths (c.sig)) { groups.push_back (g); g += e * 0.5; }
        if (groups.empty()) groups.push_back (0.0);

        // deterministic seed from the clip content, the section and the style
        juce::int64 h = 1469598103934665603LL ^ (juce::int64) (section * 131 + style * 7 + 1);
        auto mix = [&h] (juce::int64 x) { h = (h ^ x) * 1099511628211LL; };
        for (auto& n : c.notes) { mix (n.pitch); mix ((juce::int64) std::llround (n.start * 960)); mix ((juce::int64) std::llround (n.length * 960)); }
        mix (c.key); mix (c.scaleIndex); mix ((juce::int64) c.bpm); mix ((juce::int64) std::llround (L * 960));
        r.setSeed (h & 0x7fffffffffffLL);

        auto sorted = c.notes;
        std::stable_sort (sorted.begin(), sorted.end(), [] (const Note& a, const Note& b) { return a.start < b.start || (a.start == b.start && a.pitch > b.pitch); });
        for (auto& n : sorted)
        {
            if (n.start < 0 || n.start >= L) continue;
            if (! mono.empty() && std::abs (mono.back().start - n.start) < 1.0e-6) continue;   // keep the top note
            mono.push_back (n);
        }
    }

    double ms (double m) const { return m * 0.001 * bpm / 60.0; }
    double rnd (double lo, double hi) { return lo + r.nextDouble() * (hi - lo); }
    double jitter (double maxMs) { return ms (rnd (-maxMs, maxMs)); }
    int clamp7 (double v) const { return juce::jlimit (1, 127, (int) std::lround (v)); }

    void note (int inst, int pitch, double start, double len, double vel)
    {
        if (pitch < 0 || pitch > 127) return;
        notes.push_back ({ inst, pitch, start, juce::jmax (ms (6.0), len), clamp7 (vel) });
    }

    // ---------------- lanes
    Lanes& lane (int inst, float cc1 = 90, float cc11 = 100, float cc2 = 100, float cc74 = 64)
    {
        auto it = lanes.find (inst);
        if (it != lanes.end()) return it->second;
        auto& l = lanes[inst];
        l.init (L, juce::jmax (ms (8.0), 1.0 / 256.0), { cc1, cc11, cc2, cc74, 0.0f });
        l.used[Lanes::CC1] = l.used[Lanes::CC11] = true;
        return l;
    }
    void set (Lanes& l, int k, double t0, double t1, float val)
    {
        l.used[(size_t) k] = true;
        for (int i = l.index (t0); i <= l.index (t1); ++i) l.v[(size_t) k][(size_t) i] = val;
    }
    void ramp (Lanes& l, int k, double t0, double t1, float v0, float v1, double shape = 1.0)
    {
        l.used[(size_t) k] = true;
        const int a = l.index (t0), b = l.index (t1);
        for (int i = a; i <= b; ++i)
        {
            const double x = b > a ? (double) (i - a) / (b - a) : 1.0;
            l.v[(size_t) k][(size_t) i] = (float) (v0 + (v1 - v0) * std::pow (x, shape));
        }
    }
    /** Rises from lo to peak at `peakPos`, then tapers to `end` at t1 (call with t1 before the note-off). */
    void arc (Lanes& l, int k, double t0, double t1, float lo, float peak, float end, double peakPos = 0.55)
    {
        l.used[(size_t) k] = true;
        const int a = l.index (t0), b = l.index (t1);
        for (int i = a; i <= b; ++i)
        {
            const double x = b > a ? (double) (i - a) / (b - a) : 1.0;
            double v;
            if (x < peakPos) v = lo + (peak - lo) * std::pow (std::sin (0.5 * kPi * x / peakPos), 1.2);
            else v = peak + (end - peak) * std::pow ((x - peakPos) / (1.0 - peakPos), 1.3);
            l.v[(size_t) k][(size_t) i] = (float) v;
        }
    }
    /** Delayed, slightly irregular vibrato on the pitch-bend lane (added to what is there). */
    void vibrato (Lanes& l, double t0, double t1, double delayMs, double depthCents, double rateHz)
    {
        l.used[Lanes::Bend] = true;
        const int a = l.index (t0 + ms (delayMs)), b = l.index (t1);
        if (b <= a) return;
        const double dtSec = l.step * 60.0 / bpm;
        double phase = r.nextDouble() * 2.0 * kPi, wob = 0, wobTarget = 0, dep = 0;
        for (int i = a; i <= b; ++i)
        {
            if ((i - a) % 12 == 0) wobTarget = rnd (-1.0, 1.0);
            wob += (wobTarget - wob) * 0.08;
            const double t = (i - a) * dtSec;
            const double fade = juce::jlimit (0.0, 1.0, t / 0.28);
            dep = depthCents * (1.0 + 0.18 * wob) * fade;
            phase += 2.0 * kPi * rateHz * (1.0 + 0.07 * wob) * dtSec;
            l.v[Lanes::Bend][(size_t) i] += (float) (dep * 0.01 * std::sin (phase));
        }
    }
    /** Portamento: the bend starts `fromSemis` away and glides to 0 over `durMs`. */
    void slide (Lanes& l, double t, double fromSemis, double durMs)
    {
        l.used[Lanes::Bend] = true;
        const int a = l.index (t), b = l.index (t + ms (durMs));
        for (int i = a; i <= b; ++i)
        {
            const double x = b > a ? (double) (i - a) / (b - a) : 1.0;
            const double s = x * x * (3.0 - 2.0 * x);
            l.v[Lanes::Bend][(size_t) i] += (float) (fromSemis * (1.0 - s));
        }
    }
    /** A short spike (bow bite, tonguing, air) that settles back to `base` over `decayMs`. */
    void bite (Lanes& l, int k, double t, float base, float peak, double decayMs)
    {
        l.used[(size_t) k] = true;
        const int a = l.index (t), b = l.index (t + ms (decayMs));
        for (int i = a; i <= b; ++i)
        {
            const double x = b > a ? (double) (i - a) / (b - a) : 1.0;
            l.v[(size_t) k][(size_t) i] = (float) (base + (peak - base) * std::pow (1.0 - x, 1.6));
        }
    }

    // ---------------- harmony & metre
    int degreeAt (double beat) const { return c.degreeAtBeat (juce::jmax (0.0, beat) + 1.0e-4); }
    /** Chord tone `idx` (0 root, 1 third, 2 fifth, 3 seventh) of the chord at `beat`, nearest to `target`. */
    int tone (double beat, int idx, int target) const
    {
        int p = Theory::degreeToPitch (root, c.scale(), degreeAt (beat) + 2 * idx);
        while (p - target > 6) p -= 12;
        while (target - p > 6) p += 12;
        return p;
    }
    static int fold (int p, int lo, int hi)
    {
        while (p > hi) p -= 12;
        while (p < lo) p += 12;
        return p;
    }
    /** Scale step above / below a pitch (for trills and grace notes). */
    int scaleStep (int pitch, int dir) const
    {
        const int d = Theory::pitchToDegree (root, c.scale(), pitch);
        int p = Theory::degreeToPitch (root, c.scale(), d + dir);
        if (p == pitch) p = Theory::degreeToPitch (root, c.scale(), d + 2 * dir);
        return p;
    }
    double barStart (int b) const { return b * bpb; }
    double barEnd (int b) const { return juce::jmin (L, (b + 1) * bpb); }
    /** Group starts of bar b (absolute beats), only those inside the clip. */
    std::vector<double> groupStarts (int b) const
    {
        std::vector<double> v;
        for (auto g : groups) if (barStart (b) + g < barEnd (b) - 1.0e-6) v.push_back (barStart (b) + g);
        return v;
    }
    /** Average melody velocity (0..1) in [t0, t1), or the clip average when there is none. */
    double dyn (double t0, double t1) const
    {
        double s = 0; int n = 0, all = 0; double sa = 0;
        for (auto& x : c.notes)
        {
            sa += x.velocity; ++all;
            if (x.start >= t0 - 1.0e-6 && x.start < t1 - 1.0e-6) { s += x.velocity; ++n; }
        }
        if (n > 0) return juce::jlimit (0.2, 1.0, s / n);
        return all > 0 ? juce::jlimit (0.2, 1.0, sa / all) : 0.7;
    }
    bool melodyOnsetNear (double t, double tol) const
    {
        for (auto& x : c.notes) if (std::abs (x.start - t) < tol) return true;
        return false;
    }
    /** Is t on a metric group start? */
    bool onGroup (double t) const
    {
        const double inBar = t - std::floor (t / bpb + 1.0e-9) * bpb;
        for (auto g : groups) if (std::abs (inBar - g) < 1.0e-6) return true;
        return false;
    }

    // ---------------- finishing
    SectionPart finish (int style)
    {
        SectionPart part;
        part.style = style;
        // same-pitch overlaps (cyclic, so the loop seam is safe too): shorten the earlier note
        std::stable_sort (notes.begin(), notes.end(), [] (const PartNote& a, const PartNote& b)
        {
            if (a.inst != b.inst) return a.inst < b.inst;
            if (a.pitch != b.pitch) return a.pitch < b.pitch;
            return a.start < b.start;
        });
        for (size_t i = 0; i < notes.size(); ++i)
        {
            size_t j = i + 1;
            const bool last = j >= notes.size() || notes[j].inst != notes[i].inst || notes[j].pitch != notes[i].pitch;
            double nextStart;
            if (last)
            {
                size_t f = i;
                while (f > 0 && notes[f - 1].inst == notes[i].inst && notes[f - 1].pitch == notes[i].pitch) --f;
                if (f == i) continue;
                nextStart = notes[f].start + L;
            }
            else nextStart = notes[j].start;
            if (notes[i].start + notes[i].length > nextStart - ms (3.0))
                notes[i].length = juce::jmax (ms (5.0), nextStart - notes[i].start - ms (3.0));
        }
        for (auto& n : notes)
            if (n.start > -ms (60.0) && n.start < L - 1.0e-9) part.notes.push_back (n);
        std::stable_sort (part.notes.begin(), part.notes.end(), [] (const PartNote& a, const PartNote& b)
        {
            return a.start < b.start || (a.start == b.start && (a.inst < b.inst || (a.inst == b.inst && a.pitch < b.pitch)));
        });

        // controllers: RPN pitch-bend range first, then every lane that changes, at beat 0 always
        for (auto& kv : lanes)
        {
            const int inst = kv.first;
            auto& l = kv.second;
            if (! isDrum (inst))
            {
                const int rpn[][2] = { { 101, 0 }, { 100, 0 }, { 6, kBendRange }, { 38, 0 }, { 101, 127 }, { 100, 127 } };
                for (auto& x : rpn) part.ctrls.push_back ({ inst, 0, x[0], x[1], 0.0 });
            }
            static const int ccNum[] = { 1, 11, 2, 74 };
            for (int k = 0; k < Lanes::Num; ++k)
            {
                if (! l.used[(size_t) k]) continue;
                int prev = -1;
                for (int i = 0; i < l.count(); ++i)
                {
                    const double beat = i * l.step;
                    if (beat >= L - 1.0e-9) break;
                    int val;
                    if (k == Lanes::Bend)
                        val = juce::jlimit (0, 16383, 8192 + (int) std::lround (l.v[(size_t) k][(size_t) i] / kBendRange * 8191.0));
                    else
                        val = juce::jlimit (0, 127, (int) std::lround (l.v[(size_t) k][(size_t) i]));
                    if (val == prev) continue;
                    prev = val;
                    if (k == Lanes::Bend) part.ctrls.push_back ({ inst, 1, 0, val, beat });
                    else part.ctrls.push_back ({ inst, 0, ccNum[k], val, beat });
                }
            }
        }
        std::stable_sort (part.ctrls.begin(), part.ctrls.end(), [] (const PartCtrl& a, const PartCtrl& b) { return a.beat < b.beat; });
        return part;
    }
};

// One voice-led line through chord tones: one note per span, nearest to the previous note.
std::vector<int> voiceLead (Builder& b, const std::vector<double>& spanStarts, int lo, int hi, int startTarget, bool preferMotion)
{
    std::vector<int> out;
    int prev = startTarget, repeats = 0;
    for (size_t i = 0; i < spanStarts.size(); ++i)
    {
        const double t = spanStarts[i];
        int best = prev; double bestCost = 1e9;
        for (int idx = 0; idx < 3; ++idx)
            for (int oct = -1; oct <= 1; ++oct)
            {
                const int p = b.tone (t, idx, prev) + 12 * oct;
                if (p < lo || p > hi) continue;
                double cost = std::abs (p - prev);
                if (preferMotion && p == prev) cost += repeats >= 1 ? 4.0 : 1.5;
                if (idx == 0) cost += 0.6;                     // thirds and fifths sing better than roots
                cost += b.r.nextDouble() * 0.8;
                if (cost < bestCost) { bestCost = cost; best = p; }
            }
        repeats = best == prev ? repeats + 1 : 0;
        out.push_back (best);
        prev = best;
    }
    return out;
}

/** Half-bar spans: the bar start and the metric group nearest the middle. */
std::vector<double> halfBarSpans (const Builder& b)
{
    std::vector<double> v;
    for (int bar = 0; bar < b.bars; ++bar)
    {
        const auto gs = b.groupStarts (bar);
        v.push_back (b.barStart (bar));
        const double mid = b.barStart (bar) + (b.barEnd (bar) - b.barStart (bar)) * 0.5;
        double best = -1;
        for (auto g : gs) if (g > b.barStart (bar) + 0.5 && (best < 0 || std::abs (g - mid) < std::abs (best - mid))) best = g;
        if (best > 0 && b.barEnd (bar) - b.barStart (bar) >= 2.0) v.push_back (best);
    }
    return v;
}

// ============================================================================ STRINGS
void strings (Builder& b, int style)
{
    const int vn = bard::HighStrings, lo = bard::LowStrings;
    if (style == 0)   // ------------------------------------------------ Arco Legato
    {
        auto& lv = b.lane (vn, 50, 90, 100, 64);
        auto& ll = b.lane (lo, 50, 90, 100, 64);
        const auto spans = halfBarSpans (b);
        const auto line = voiceLead (b, spans, 67, 86, b.tone (0, 1, 76), true);
        const size_t N = spans.size();
        std::vector<double> ons;   // human onsets first, so overlaps and gaps are measured to the real next note-on
        for (auto sp : spans) ons.push_back (sp + b.jitter (6.0));
        for (size_t i = 0; i < N; ++i)
        {
            const double s = spans[i];
            const double nextS = i + 1 < N ? spans[i + 1] : spans[0] + b.L;
            const double nextOn = i + 1 < N ? ons[i + 1] : ons[0] + b.L;
            const int nextP = line[(i + 1) % N];
            const int interval = nextP - line[i];
            const bool phraseEdge = std::fmod (nextS + 1.0e-6, 2.0 * b.bpb) < 1.0e-3;   // every two bars
            const bool gap = phraseEdge || std::abs (interval) >= 5 || interval == 0;   // repeated notes change bow
            const double on = ons[i];
            const double off = gap ? nextOn - b.ms (b.rnd (30.0, 80.0)) : nextOn + b.ms (b.rnd (10.0, 30.0));
            const double d = b.dyn (s, nextS);
            b.note (vn, line[i], on, off - on, 72 + 38 * d);
            // vibrato on held notes, portamento into the next note when it is slurred
            if (off - on > b.ms (350.0)) b.vibrato (lv, on, off, b.rnd (180.0, 320.0), b.rnd (18.0, 26.0), b.rnd (5.2, 5.9));
            if (! gap && interval != 0)
            {
                const double from = std::abs (interval) <= kBendRange ? -interval : (interval > 0 ? -1.0 : 1.0);
                b.slide (lv, nextS, from, b.rnd (60.0, 90.0));
            }
            // bow bite on every fresh bow stroke (after a gap), a gentle one on slurred changes
            const bool fresh = i == 0 || std::fmod (s + 1.0e-6, 2.0 * b.bpb) < 1.0e-3
                               || std::abs (line[i] - line[(i + N - 1) % N]) >= 5;
            if (fresh) b.bite (lv, Lanes::CC74, juce::jmax (0.0, on), 64, (float) (88 + 20 * d), b.rnd (50.0, 150.0));
            else b.bite (lv, Lanes::CC74, juce::jmax (0.0, on), 64, 74, 50.0);
        }
        // CC1 / CC11 arcs over two-bar phrases
        for (int bar = 0; bar < b.bars; bar += 2)
        {
            const double p0 = b.barStart (bar), p1 = b.barEnd (juce::jmin (b.bars - 1, bar + 1));
            const double d = b.dyn (p0, p1);
            b.arc (lv, Lanes::CC1, p0, p1 - b.ms (60.0), (float) (40 + 25 * d), (float) (84 + 38 * d), 55);
            b.arc (lv, Lanes::CC11, p0, p1 - b.ms (60.0), (float) (78 + 10 * d), (float) (104 + 18 * d), 84);
        }
        // low strings: the chord root, a bar each, slurred, bow change every two bars
        for (int bar = 0; bar < b.bars; ++bar)
        {
            const double s = b.barStart (bar), e = b.barEnd (bar);
            const int p = Builder::fold (b.tone (s, 0, 43), 36, 52);
            const bool gap = (bar + 1) % 2 == 0;
            const double off = gap ? e - b.ms (b.rnd (30.0, 80.0)) : e + b.ms (b.rnd (10.0, 30.0));
            const double d = b.dyn (s, e);
            b.note (lo, p, s, off - s, 78 + 30 * d);
            b.arc (ll, Lanes::CC1, s, e - b.ms (60.0), (float) (45 + 20 * d), (float) (80 + 35 * d), 58);
            b.arc (ll, Lanes::CC11, s, e - b.ms (60.0), 80, (float) (100 + 20 * d), 86);
            if (e - s > b.ms (500.0)) b.vibrato (ll, s, off, b.rnd (260.0, 360.0), b.rnd (10.0, 15.0), b.rnd (4.7, 5.3));
            if (gap || bar == 0) b.bite (ll, Lanes::CC74, s, 64, (float) (84 + 16 * d), b.rnd (60.0, 140.0));
        }
    }
    else if (style == 1)   // ------------------------------------------- Spiccato
    {
        auto& lv = b.lane (vn, 90, 104, 100, 64);
        auto& ll = b.lane (lo, 90, 104, 100, 64);
        const double step = 0.5;
        int k = 0;
        for (int bar = 0; bar < b.bars; ++bar)
        {
            const double d = b.dyn (b.barStart (bar), b.barEnd (bar));
            b.set (lv, Lanes::CC1, b.barStart (bar), b.barEnd (bar), (float) (78 + 36 * d));
            b.set (ll, Lanes::CC1, b.barStart (bar), b.barEnd (bar), (float) (78 + 36 * d));
            for (double t = b.barStart (bar); t < b.barEnd (bar) - 1.0e-6; t += step, ++k)
            {
                const bool down = std::abs (t - b.barStart (bar)) < 1.0e-6, grp = b.onGroup (t);
                const double vel = down ? b.rnd (117, 122) : grp ? b.rnd (108, 116) : b.rnd (95, 104);
                static const int pattern[] = { 0, 2, 1, 2 };
                int p = b.tone (t, pattern[k % 4], 72);
                p = Builder::fold (p, 64, 81);
                const double len = step * b.rnd (0.15, 0.30);
                b.note (vn, p, t + b.jitter (4.0), len, vel);
                const int bass = Builder::fold (b.tone (t, 0, 43), 36, 50) + (grp ? 0 : 12);
                b.note (lo, bass, t + b.jitter (4.0), step * b.rnd (0.15, 0.30), vel - 4);
                b.bite (lv, Lanes::CC74, juce::jmax (0.0, t), 64, (float) (76 + (vel - 95) * 0.6), 45.0);
                b.bite (ll, Lanes::CC74, juce::jmax (0.0, t), 64, (float) (74 + (vel - 95) * 0.5), 45.0);
            }
        }
    }
    else if (style == 2)   // ------------------------------------------- Pizzicato
    {
        auto& lv = b.lane (vn, 0, 100, 100, 64);   // CC1 at zero: no bow, no swells
        auto& ll = b.lane (lo, 0, 100, 100, 64);
        juce::ignoreUnused (lv, ll);
        const double len = b.ms (50.0);
        for (int bar = 0; bar < b.bars; ++bar)
        {
            const auto gs = b.groupStarts (bar);
            std::vector<double> hits (gs.begin(), gs.end());
            // follow the melody: an extra pluck on an offbeat eighth where the melody has an onset
            for (double t = b.barStart (bar) + 0.5; t < b.barEnd (bar) - 1.0e-6; t += 1.0)
                if (! b.onGroup (t) && b.melodyOnsetNear (t, 0.05)) hits.push_back (t);
            std::sort (hits.begin(), hits.end());
            for (auto t : hits)
            {
                const bool down = std::abs (t - b.barStart (bar)) < 1.0e-6;
                const double base = down ? b.rnd (100, 110) : b.onGroup (t) ? b.rnd (88, 98) : b.rnd (80, 88);
                for (int idx = 0; idx < 3; ++idx)
                {
                    const int p = Builder::fold (b.tone (t, idx, 64 + idx * 4), 57, 79);
                    b.note (vn, p, t + b.jitter (10.0), len, base + b.rnd (-4, 4));   // +/-10 ms across the chord
                }
                if (down || b.onGroup (t))
                {
                    const int idx = down ? 0 : (std::fmod (t - b.barStart (bar), 2.0) < 1.0 ? 2 : 0);
                    b.note (lo, Builder::fold (b.tone (t, idx, 43), 36, 52), t + b.jitter (10.0), len, base - 2);
                }
            }
        }
    }
    else   // ------------------------------------------------------------ Tremolo
    {
        auto& lv = b.lane (vn, 60, 100, 100, 64);
        auto& ll = b.lane (lo, 60, 100, 100, 64);
        const double step = 0.125;
        for (int bar = 0; bar < b.bars; ++bar)
        {
            const double s = b.barStart (bar), e = b.barEnd (bar);
            const double d = b.dyn (s, e);
            for (auto* l : { &lv, &ll })
            {
                b.ramp (*l, Lanes::CC1, s, s + b.ms (120.0), (float) (90 + 20 * d), 45);
                b.ramp (*l, Lanes::CC1, s + b.ms (120.0), e - b.ms (60.0), 45, (float) (95 + 30 * d), 1.6);
            }
            for (double t = s; t < e - 1.0e-6; t += step)
            {
                for (int idx : { 1, 2 })
                    b.note (vn, Builder::fold (b.tone (t, idx, 74 + idx * 2), 67, 86), t + b.jitter (3.0), step * 0.7, b.rnd (68, 90));
                b.note (lo, Builder::fold (b.tone (t, 0, 43), 36, 52), t + b.jitter (3.0), step * 0.7, b.rnd (70, 88));
            }
        }
    }
}

// ============================================================================ WOODWINDS
struct LinePlan { int pitch; double on, off; double vel; bool sustained; bool fresh; };

/** Monophonic legato phrasing of a line: overlaps, breaths every two bars and after wide leaps, accents on upward leaps. */
std::vector<LinePlan> phraseLine (Builder& b, const std::vector<Note>& line, int shift, int lo, int hi)
{
    std::vector<LinePlan> out;
    const size_t N = line.size();
    std::vector<double> ons;   // human onsets first: overlaps and breaths are measured to the real next note-on
    for (auto& n : line) ons.push_back (n.start + b.jitter (5.0));
    for (size_t i = 0; i < N; ++i)
    {
        const auto& n = line[i];
        const int p = Builder::fold (n.pitch + shift, lo, hi);
        const double nominalEnd = n.start + juce::jmax (1.0 / 16.0, n.playedLength());
        const double ns = i + 1 < N ? ons[i + 1] : ons[0] + b.L;
        const int np = Builder::fold (line[(i + 1) % N].pitch + shift, lo, hi);
        const int prevP = out.empty() ? p : out.back().pitch;
        double off;
        bool slurred = ns - nominalEnd <= juce::jmax (0.125, b.ms (60.0));
        if (slurred) off = ns + b.ms (b.rnd (10.0, 30.0));
        else off = juce::jmin (nominalEnd, ns - b.ms (30.0));
        const bool phraseEdge = std::floor ((ns + 1.0e-6) / (2.0 * b.bpb)) != std::floor ((n.start + 1.0e-6) / (2.0 * b.bpb));
        if (slurred && (phraseEdge || std::abs (np - p) >= 5))
        {
            off = ns - b.ms (b.rnd (30.0, 80.0));   // a breath
            slurred = false;
        }
        else if (slurred && np == p)
        {
            off = ns - b.ms (b.rnd (30.0, 45.0));   // a repeated note is tongued again
            slurred = false;
        }
        double vel = juce::jlimit (60.0, 112.0, 40.0 + n.velocity * 80.0);
        if (p - prevP >= 3) vel += 12;               // accent on upward leaps
        const bool fresh = out.empty() || ! (out.back().off > ons[i]);
        out.push_back ({ p, ons[i], off, vel, off - n.start >= b.ms (380.0), fresh });
    }
    return out;
}

void windCurves (Builder& b, Lanes& l, const LinePlan& x, double vibDepth)
{
    const double s = juce::jmax (0.0, x.on), e = x.off;
    if (x.sustained)
    {
        const double rise = b.ms (b.rnd (80.0, 150.0));
        b.ramp (l, Lanes::CC2, s, s + rise, x.fresh ? 40.0f : 70.0f, (float) (96 + (x.vel - 80) * 0.3), 0.7);
        b.arc (l, Lanes::CC2, s + rise, e - b.ms (40.0), (float) (96 + (x.vel - 80) * 0.3), 112, 84, 0.5);
        b.arc (l, Lanes::CC11, s, e - b.ms (40.0), 72, (float) (102 + (x.vel - 80) * 0.4), 80, 0.6);
        if (vibDepth > 0) b.vibrato (l, s, e, b.rnd (250.0, 350.0), vibDepth * b.rnd (0.85, 1.15), b.rnd (4.8, 5.4));
    }
    else
    {
        b.bite (l, Lanes::CC2, s, 92, x.fresh ? 112.0f : 100.0f, 60.0);
        b.set (l, Lanes::CC11, s, e, (float) juce::jlimit (70.0, 110.0, 80 + (x.vel - 80) * 0.5));
    }
}

/** Flute register: move the melody by octaves so its middle sits near G5. */
int fluteShift (const Builder& b)
{
    if (b.mono.empty()) return 12;
    std::vector<int> ps;
    for (auto& n : b.mono) ps.push_back (n.pitch);
    std::sort (ps.begin(), ps.end());
    const int median = ps[ps.size() / 2];
    return (int) std::lround ((79 - median) / 12.0) * 12;
}

/** The oboe's inner line: a chord third or fifth per half bar (or bar), voice-led around G4. */
std::vector<Note> innerLine (Builder& b, bool halfBars)
{
    std::vector<double> spans;
    if (halfBars) spans = halfBarSpans (b);
    else for (int bar = 0; bar < b.bars; ++bar) spans.push_back (b.barStart (bar));
    const auto ps = voiceLead (b, spans, 62, 79, b.tone (0, 1, 69), false);
    std::vector<Note> v;
    for (size_t i = 0; i < spans.size(); ++i)
    {
        Note n;
        n.pitch = ps[i];
        n.start = spans[i];
        const double next = i + 1 < spans.size() ? spans[i + 1] : b.L;
        n.length = next - n.start;
        n.velocity = (float) b.dyn (n.start, next) * 0.9f;
        v.push_back (n);
    }
    return v;
}

void woodwinds (Builder& b, int style)
{
    const int fl = bard::Flute, ob = bard::Oboe;
    auto& lf = b.lane (fl, 64, 86, 92, 64);
    auto& lo = b.lane (ob, 64, 86, 92, 64);
    lf.used[Lanes::CC2] = lo.used[Lanes::CC2] = true;
    const int shift = fluteShift (b);

    if (style == 0 || style == 2)
    {
        // oboe: sustained inner line, phrased like the flute
        for (auto& x : phraseLine (b, innerLine (b, style == 0), 0, 62, 79))
        {
            b.note (ob, x.pitch, x.on, x.off - x.on, x.vel - 6);
            windCurves (b, lo, x, 14.0);
        }
    }

    if (style == 0)   // -------------------------------------------------- Legato Phrasing
    {
        for (auto& x : phraseLine (b, b.mono, shift, 67, 98))
        {
            b.note (fl, x.pitch, x.on, x.off - x.on, x.vel);
            windCurves (b, lf, x, 13.0);
        }
    }
    else if (style == 1)   // --------------------------------------------- Staccato
    {
        const size_t N = b.mono.size();
        int prevP = -1;
        for (size_t i = 0; i < N; ++i)
        {
            const auto& n = b.mono[i];
            const double ns = i + 1 < N ? b.mono[i + 1].start : b.mono[0].start + b.L;
            const int p = Builder::fold (n.pitch + shift, 67, 98);
            const double span = juce::jmax (1.0 / 16.0, juce::jmin (ns, n.start + juce::jmax (n.length, 0.25)) - n.start);
            const int reps = span >= 1.0 - 1.0e-6 ? (int) std::floor (span / 0.5 + 1.0e-6) : 1;   // long notes re-tongued in eighths
            const double step = reps > 1 ? 0.5 : juce::jmin (0.5, ns - n.start);
            for (int k = 0; k < reps; ++k)
            {
                const double t = n.start + k * step;
                double vel = juce::jlimit (60.0, 110.0, 40.0 + n.velocity * 80.0) + (b.onGroup (t) ? 10 : 0);
                if (k == 0 && prevP >= 0 && p - prevP >= 3) vel += 12;
                b.note (fl, p, t + b.jitter (4.0), step * b.rnd (0.25, 0.35), vel);
                b.bite (lf, Lanes::CC2, juce::jmax (0.0, t), 84, 110, 40.0);
            }
            prevP = p;
        }
        // oboe: offbeat chord tones, staccato
        int k = 0;
        for (int bar = 0; bar < b.bars; ++bar)
            for (double t = b.barStart (bar) + 0.5; t < b.barEnd (bar) - 1.0e-6; t += 1.0, ++k)
            {
                if (b.onGroup (t)) continue;
                const int p = Builder::fold (b.tone (t, 1 + (k % 2), 70), 62, 79);
                b.note (ob, p, t + b.jitter (4.0), 0.5 * b.rnd (0.25, 0.35), b.rnd (84, 98));
                b.bite (lo, Lanes::CC2, t, 84, 108, 40.0);
            }
        b.set (lf, Lanes::CC11, 0, b.L, 96);
        b.set (lo, Lanes::CC11, 0, b.L, 92);
    }
    else   // ------------------------------------------------------------ Trills & Ornaments
    {
        const auto plan = phraseLine (b, b.mono, shift, 67, 98);
        for (size_t i = 0; i < plan.size(); ++i)
        {
            const auto& x = plan[i];
            const int prevP = i > 0 ? plan[i - 1].pitch : x.pitch;
            // grace note from the scale step below before an upward leap of a fourth or more... or a third
            if (x.pitch - prevP >= 4)
            {
                const int g = b.scaleStep (x.pitch, -1);
                b.note (fl, g, x.on - b.ms (70.0), b.ms (80.0), x.vel - 12);
            }
            const double dur = x.off - x.on;
            if (dur >= juce::jmax (1.0, b.ms (600.0)))
            {
                // main note, then a trill with the upper neighbour, then a turn (lower neighbour, main)
                const int up = b.scaleStep (x.pitch, 1), down = b.scaleStep (x.pitch, -1);
                const double trillStart = x.on + juce::jmax (0.25, dur * 0.2);
                const double turnStart = x.off - juce::jmax (0.25, b.ms (160.0));
                const double ts = juce::jmax (1.0 / 16.0, b.ms (75.0));
                b.note (fl, x.pitch, x.on, trillStart - x.on + b.ms (8.0), x.vel);
                bool hi = true;
                double t = trillStart;
                for (; t < turnStart - ts * 0.5; t += ts, hi = ! hi)
                    b.note (fl, hi ? up : x.pitch, t, ts + b.ms (8.0), x.vel - (hi ? 8 : 12));
                const double half = (x.off - t) * 0.5;
                b.note (fl, down, t, half + b.ms (8.0), x.vel - 10);
                b.note (fl, x.pitch, t + half, x.off - (t + half), x.vel - 6);
                LinePlan curves = x;
                windCurves (b, lf, curves, 0.0);   // no vibrato on a trill
            }
            else
            {
                b.note (fl, x.pitch, x.on, dur, x.vel);
                windCurves (b, lf, x, 12.0);
            }
        }
    }
}

// ============================================================================ BRASS
double pushMs (Builder& b, int inst)
{
    switch (inst)
    {
        case bard::Trumpets:  return b.rnd (15.0, 20.0);
        case bard::Horns:     return b.rnd (25.0, 30.0);
        case bard::Trombones: return b.rnd (30.0, 35.0);
        default:              return b.rnd (35.0, 40.0);   // tuba
    }
}

/** A brass note pushed early to compensate for the slow attack. */
void brassNote (Builder& b, int inst, int pitch, double t, double len, double vel)
{
    const double push = b.ms (pushMs (b, inst));
    b.note (inst, pitch, t - push, len + push, vel);
}

/** Steep CC1 bloom: fast rise to full after the attack, then settle. */
void bloom (Builder& b, Lanes& l, double t, double end, float base, float settle)
{
    const double rise = b.ms (b.rnd (120.0, 180.0));
    const double s = juce::jmax (0.0, t);
    b.ramp (l, Lanes::CC1, s, s + rise, base, 127, 0.6);
    const double settleEnd = juce::jmin (end, s + rise + b.ms (280.0));
    if (settleEnd > s + rise) b.ramp (l, Lanes::CC1, s + rise, settleEnd, 127, settle, 1.0);
    if (end > settleEnd) b.set (l, Lanes::CC1, settleEnd, end, settle);
}

void brass (Builder& b, int style)
{
    const int hn = bard::Horns, tp = bard::Trumpets, tb = bard::Trombones, tu = bard::Tuba;
    auto& lh = b.lane (hn, 80, 100);
    auto& lt = b.lane (tp, 80, 100);
    auto& lb = b.lane (tb, 80, 100);
    auto& lu = b.lane (tu, 80, 100);

    if (style == 0)   // -------------------------------------------------- Fanfare
    {
        // trumpets: the melody, detached, in the trumpet register
        int tShift = 0;
        if (! b.mono.empty())
        {
            std::vector<int> ps;
            for (auto& n : b.mono) ps.push_back (n.pitch);
            std::sort (ps.begin(), ps.end());
            tShift = (int) std::lround ((72 - ps[ps.size() / 2]) / 12.0) * 12;
        }
        const size_t N = b.mono.size();
        for (size_t i = 0; i < N; ++i)
        {
            const auto& n = b.mono[i];
            const double ns = i + 1 < N ? b.mono[i + 1].start : b.mono[0].start + b.L;
            const double len = juce::jmax (1.0 / 16.0, juce::jmin (n.playedLength(), ns - n.start) * 0.72);
            const bool accent = b.onGroup (n.start) || n.velocity > 0.8f;
            const double vel = accent ? b.rnd (112, 124) : juce::jlimit (96.0, 112.0, 60.0 + n.velocity * 55.0);
            brassNote (b, tp, Builder::fold (n.pitch + tShift, 58, 84), n.start, len, vel);
            if (accent) bloom (b, lt, n.start - b.ms (17.0), n.start + len, 60, 104);
        }
        // horns: third + fifth on every metric group; low brass: stab, then a pedal; tuba: root
        for (int bar = 0; bar < b.bars; ++bar)
        {
            const auto gs = b.groupStarts (bar);
            for (size_t g = 0; g < gs.size(); ++g)
            {
                const double t = gs[g], e = g + 1 < gs.size() ? gs[g + 1] : b.barEnd (bar);
                const bool down = g == 0;
                const double vel = down ? b.rnd (110, 122) : b.rnd (100, 110);
                for (int idx : { 1, 2 })
                    brassNote (b, hn, Builder::fold (b.tone (t, idx, 62 + idx * 3), 55, 72), t, (e - t) * 0.85, vel - idx * 2);
                bloom (b, lh, t - b.ms (27.0), e - b.ms (60.0), 62, 100);
            }
            const double s = b.barStart (bar), e = b.barEnd (bar);
            const int r = Builder::fold (b.tone (s, 0, 48), 41, 55);
            const double stab = juce::jmin (0.65, (e - s) * 0.3);
            brassNote (b, tb, r, s, stab, b.rnd (116, 125));
            brassNote (b, tb, r - 5 >= 36 ? r - 5 : r + 7, s, stab, b.rnd (112, 120));
            if (e - s >= 2.0)
            {
                const double ps = s + 0.75;
                brassNote (b, tb, r, ps, e - ps - b.ms (40.0), 86);
                brassNote (b, tb, r - 5 >= 36 ? r - 5 : r + 7, ps, e - ps - b.ms (40.0), 82);
                b.arc (lb, Lanes::CC1, ps, e - b.ms (80.0), 70, 112, 86);
            }
            bloom (b, lb, s - b.ms (32.0), s + stab, 66, 96);
            brassNote (b, tu, Builder::fold (b.tone (s, 0, 36), 28, 43), s, (e - s) - b.ms (40.0), b.rnd (110, 120));
            bloom (b, lu, s - b.ms (37.0), e - b.ms (80.0), 64, 98);
        }
    }
    else if (style == 1)   // --------------------------------------------- Legato Swells
    {
        for (int bar = 0; bar < b.bars; ++bar)
        {
            const double s = b.barStart (bar), e = b.barEnd (bar);
            const double d = b.dyn (s, e);
            const double overlap = b.ms (b.rnd (10.0, 30.0));
            const double vel = 72 + 16 * d;
            auto swell = [&b, d] (Lanes& l, double t0, double t1)
            {
                b.arc (l, Lanes::CC1, t0, t1, 40, (float) (96 + 26 * d), 54, 0.55);
                b.arc (l, Lanes::CC11, t0, t1, 70, (float) (108 + 16 * d), 78, 0.55);
            };
            for (int idx = 0; idx < 3; ++idx)
                brassNote (b, hn, Builder::fold (b.tone (s, idx, 60 + idx * 3), 53, 72), s, e - s + overlap, vel);
            swell (lh, juce::jmax (0.0, s - b.ms (27.0)), e - b.ms (60.0));
            const int r = Builder::fold (b.tone (s, 0, 48), 41, 55);
            brassNote (b, tb, r, s, e - s + overlap, vel - 4);
            brassNote (b, tb, r - 5 >= 36 ? r - 5 : r + 7, s, e - s + overlap, vel - 6);
            swell (lb, juce::jmax (0.0, s - b.ms (32.0)), e - b.ms (60.0));
            brassNote (b, tu, Builder::fold (b.tone (s, 0, 36), 28, 43), s, e - s + overlap, vel - 2);
            swell (lu, juce::jmax (0.0, s - b.ms (37.0)), e - b.ms (60.0));
            if (bar % 2 == 1)   // trumpets join the second bar of every phrase, on top
            {
                brassNote (b, tp, Builder::fold (b.tone (s, 2, 72), 65, 79), s, e - s + overlap, vel + 2);
                swell (lt, juce::jmax (0.0, s - b.ms (17.0)), e - b.ms (60.0));
            }
        }
    }
    else   // ------------------------------------------------------------ Marcato Stabs
    {
        for (int bar = 0; bar < b.bars; ++bar)
        {
            const auto gs = b.groupStarts (bar);
            for (size_t g = 0; g < gs.size(); ++g)
            {
                const double t = gs[g], e = g + 1 < gs.size() ? gs[g + 1] : b.barEnd (bar);
                const double len = 0.4 * juce::jmin (1.0, e - t);
                const double vel = g == 0 ? b.rnd (124, 127) : b.rnd (112, 120);
                for (int idx = 0; idx < 3; ++idx)
                    brassNote (b, hn, Builder::fold (b.tone (t, idx, 60 + idx * 3), 53, 72), t, len, vel - 2);
                brassNote (b, tp, Builder::fold (b.tone (t, 0, 72), 65, 79), t, len, vel);
                brassNote (b, tp, Builder::fold (b.tone (t, 2, 76), 67, 84), t, len, vel - 3);
                const int r = Builder::fold (b.tone (t, 0, 48), 41, 55);
                brassNote (b, tb, r, t, len, vel);
                brassNote (b, tb, r - 5 >= 36 ? r - 5 : r + 7, t, len, vel - 2);
                brassNote (b, tu, Builder::fold (b.tone (t, 0, 36), 28, 43), t, len, vel - 1);
                for (auto* l : { &lh, &lt, &lb, &lu })
                {
                    const double s = juce::jmax (0.0, t - b.ms (25.0));
                    b.ramp (*l, Lanes::CC1, s, s + b.ms (40.0), 70, 127, 0.7);
                    b.ramp (*l, Lanes::CC1, s + b.ms (40.0), juce::jmin (e, s + b.ms (190.0)), 127, 88);
                }
            }
            // triplet pickup in the low brass into every other downbeat
            const double e = b.barEnd (bar);
            if (bar % 2 == 1 && e - b.barStart (bar) >= 2.0)
            {
                const double t0 = e - 1.0;
                const int target = Builder::fold (b.tone (e, 0, 48), 41, 55);
                const int p[3] = { b.scaleStep (b.scaleStep (b.scaleStep (target, -1), -1), -1), b.scaleStep (b.scaleStep (target, -1), -1), b.scaleStep (target, -1) };
                for (int k = 0; k < 3; ++k)
                {
                    brassNote (b, tb, p[k], t0 + k / 3.0, 0.22, 112 + k * 5);
                    brassNote (b, tu, p[k] - 12 >= 28 ? p[k] - 12 : p[k], t0 + k / 3.0, 0.22, 110 + k * 5);
                }
            }
        }
    }
}

// ============================================================================ DRUMS
struct Hands
{
    bool right = true;
    double next() { right = ! right; return right ? 4.0 : -4.0; }   // subtle left / right velocity difference
};

void drums (Builder& b, int style)
{
    const int tim = bard::Timpani, kit = bard::Percussion;
    auto& lt = b.lane (tim, style == 2 ? 0 : 64, 110);
    auto& lk = b.lane (kit, style == 2 ? 0 : 64, 110);
    const int tR = Builder::fold (Theory::degreeToPitch (b.root, b.c.scale(), 0), 41, 52);
    const int tF = tR - 5 >= 36 ? tR - 5 : tR + 7;
    Hands hT, hS, hK;
    const double hitLen = b.ms (60.0);
    auto timp = [&] (int p, double t, double vel) { b.note (tim, p, t + b.jitter (3.0), hitLen, vel + hT.next()); };
    auto hit = [&] (int p, double t, double vel, Hands& h) { b.note (kit, p, t + b.jitter (3.0), hitLen, vel + h.next()); };

    /** A roll from t0 to t1, landing on the next downbeat: a note-repeat stream (style 1) or one held note + CC1 swell (style 2). */
    auto roll = [&] (int inst, int pitch, double t0, double t1, double v0, double v1, double intervalMs, Hands& h)
    {
        if (t1 <= t0) return;
        if (style == 2)
        {
            b.note (inst, pitch, t0, t1 - t0 - b.ms (10.0), v0);
            auto& l = inst == tim ? lt : lk;
            const int a = l.index (t0), z = l.index (t1 - b.ms (10.0));
            for (int i = a; i <= z; ++i)
            {
                const double x = z > a ? (double) (i - a) / (z - a) : 1.0;
                l.v[Lanes::CC1][(size_t) i] = juce::jmax (l.v[Lanes::CC1][(size_t) i], (float) (20 + 107 * std::pow (x, 1.3)));
            }
            if (z + 1 < l.count()) l.v[Lanes::CC1][(size_t) z + 1] = 0;
            return;
        }
        const double step = b.ms (intervalMs);
        const int n = juce::jmax (2, (int) std::floor ((t1 - t0) / step));
        for (int k = 0; k < n; ++k)
        {
            const double x = (double) k / (n - 1);
            b.note (inst, pitch, t0 + k * step, juce::jmin (hitLen, step * 0.9), v0 + (v1 - v0) * std::pow (x, 1.4) + h.next() * 1.2);
        }
    };

    for (int bar = 0; bar < b.bars; ++bar)
    {
        const double s = b.barStart (bar), e = b.barEnd (bar);
        const auto gs = b.groupStarts (bar);
        const double d = b.dyn (s, e);
        const bool phraseEnd = bar % 2 == 1 || bar == b.bars - 1;
        const bool bigEnd = bar % 4 == 3 || bar == b.bars - 1;

        if (style == 0)   // ---------------------------------------------- Battle Groove
        {
            for (size_t g = 0; g < gs.size(); ++g)
            {
                const double t = gs[g], ge = g + 1 < gs.size() ? gs[g + 1] : e;
                const bool down = g == 0;
                if (g % 2 == 0 || gs.size() <= 3) hit (perc::GranCassa, t, down ? 116 : 98, hK);
                if (g % 2 == 1)
                {
                    const bool lastBack = g + 2 >= gs.size();
                    hit (lastBack ? perc::SnareAccent : perc::Snare, t, (lastBack ? 108 : 102) + 8 * d, hS);
                    if (t - 0.25 > s) hit (perc::Snare, t - 0.25, b.rnd (40, 55), hS);   // ghost note before the backbeat
                }
                else if (b.r.nextFloat() < 0.35f && t + 0.25 < ge) hit (perc::Snare, t + 0.25, b.rnd (38, 50), hS);
                // taiko toms on the offbeat of each group
                if (ge - t >= 1.0 - 1.0e-6) hit (g % 2 == 0 ? perc::TomLow : perc::TomLowMid, t + 0.5, b.rnd (90, 102), hK);
                if (ge - t >= 1.5 - 1.0e-6) hit (perc::TomMid, t + 1.0, b.rnd (86, 96), hK);
                timp (g % 2 == 0 ? tR : tF, t, down ? 116 : 100 + 6 * d);
            }
            if (bar % 4 == 0) hit (perc::Cymbal, s, 112, hK);
            if (bar == 0 && b.bars >= 4) hit (perc::TamTam, s, 92, hK);
            if (phraseEnd && e - s >= 2.0)   // timpani pickup into the next phrase
                for (int k = 0; k < 4; ++k) timp (k % 2 == 0 ? tF : tR, e - 0.5 + k * 0.125, 92 + k * 8);
        }
        else   // ----------------------------------------------------------- Rolls (note repeat / held + CC1)
        {
            hit (perc::GranCassa, s, 112, hK);
            timp (tR, s, 114);
            if (bar % 4 == 0) hit (perc::Cymbal, s, 116, hK);
            for (size_t g = 1; g < gs.size(); ++g)
                if (! (phraseEnd && gs[g] >= e - 2.0 - 1.0e-6)) timp (g % 2 == 0 ? tR : tF, gs[g], 92 + 8 * d);
            if (phraseEnd)
            {
                const double r0 = juce::jmax (s, e - 2.0);
                roll (tim, tF, r0, e, 48, 122, 55.0, hT);
                if (bigEnd)
                {
                    roll (kit, perc::Snare, s, e, 30, 118, 45.0, hS);
                    roll (kit, perc::Cymbal, r0, e, 24, 100, 70.0, hK);
                }
            }
        }
    }
    if (style != 0)
    {
        // CC1 at zero between the held rolls so each swell starts from silence (style 2); constant otherwise
        if (style == 1) { b.set (lt, Lanes::CC1, 0, b.L, 64); b.set (lk, Lanes::CC1, 0, b.L, 64); }
    }
}
} // namespace

SectionPart makePart (const Clip& c, int section, int style)
{
    if (c.lengthBeats <= 0 || c.notes.empty() || section < 0 || section >= NumOrchSections) return {};
    style = juce::jlimit (0, juce::jmax (0, styleNames (section).size() - 1), style);
    Builder b (c, section, style);
    if (b.mono.empty() && section != SecDrums && section != SecStrings && section != SecBrass) return {};
    switch (section)
    {
        case SecStrings:   strings (b, style); break;
        case SecWoodwinds: woodwinds (b, style); break;
        case SecBrass:     brass (b, style); break;
        default:           drums (b, style); break;
    }
    return b.finish (style);
}

void transpose (SectionPart& p, int semis, int snapKey, const ScaleDef* scale)
{
    for (auto& n : p.notes)
    {
        if (isDrum (n.inst)) continue;
        int q = n.pitch + semis;
        if (snapKey >= 0 && scale != nullptr) q = Theory::snapToScale (q, snapKey, *scale);
        n.pitch = juce::jlimit (0, 127, q);
    }
}

SectionPart bake (const SectionPart& p, double len, int passes, double speed)
{
    SectionPart out;
    out.style = p.style;
    speed = juce::jlimit (0.0625, 8.0, speed);
    passes = juce::jmax (1, passes);
    for (int k = 0; k < passes; ++k)
    {
        for (auto n : p.notes)
        {
            double s = n.start + k * len;
            if (s < 0) { n.length += s; s = 0; }   // pushed before the very first downbeat
            if (n.length <= 0) continue;
            n.start = s / speed;
            n.length /= speed;
            out.notes.push_back (n);
        }
        for (auto c : p.ctrls)
        {
            if (k > 0 && c.type == 0 && (c.number == 101 || c.number == 100 || c.number == 6 || c.number == 38)) continue;   // RPN once
            c.beat = (c.beat + k * len) / speed;
            out.ctrls.push_back (c);
        }
    }
    std::stable_sort (out.notes.begin(), out.notes.end(), [] (const PartNote& a, const PartNote& b) { return a.start < b.start; });
    std::stable_sort (out.ctrls.begin(), out.ctrls.end(), [] (const PartCtrl& a, const PartCtrl& b) { return a.beat < b.beat; });
    return out;
}
} // namespace arp::Orchestrator
