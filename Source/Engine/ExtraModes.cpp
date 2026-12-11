#include "ExtraModes.h"
#include <cmath>
#include <array>

namespace arp::ExtraModes
{
juce::StringArray moodNames()   { juce::StringArray s; for (auto& m : moods()) s.add (m.name); return s; }
juce::StringArray grooveNames() { juce::StringArray s; for (auto& g : grooves()) s.add (g.name); return s; }
juce::StringArray phraseNames() { juce::StringArray s; for (auto& p : phraseStyles()) s.add (p.feel.name); return s; }

juce::String describe (GenMode m, int style)
{
    auto pick = [style] (const auto& v) -> juce::String
    {
        if (v.empty()) return {};
        return v[(size_t) juce::jlimit (0, (int) v.size() - 1, style)].description;
    };
    if (m == GenMode::Theme) return pick (moods());
    if (m == GenMode::Groove) return pick (grooves());
    if (m == GenMode::Phrase)
    {
        const auto& p = phraseStyles();
        return p.empty() ? juce::String() : juce::String (p[(size_t) juce::jlimit (0, (int) p.size() - 1, style)].feel.description);
    }
    return {};
}

bool fifthAbove (const ScaleDef& sc, int degree)
{
    const auto ch = Theory::diatonicChord (sc, degree, false);
    return ch.size() >= 3 && ((ch[2] - ch[0]) % 12 + 12) % 12 == 7;
}

bool progressionIsConsonant (const ScaleDef& sc, const juce::String& prog)
{
    if (sc.steps.size() < 7) return true;
    const auto degs = Theory::parseProgression (prog);
    if (degs.empty()) return false;
    for (auto d : degs) if (! fifthAbove (sc, d)) return false;
    return true;
}

MoodContext moodContext (int mood, juce::Random& r)
{
    const auto& m = moods()[(size_t) juce::jlimit (0, (int) moods().size() - 1, mood)];
    MoodContext x { 0, (double) m.bpmLo, {} };
    juce::Array<int> found;
    for (auto* name : m.scales)
        for (int i = 0; i < (int) Theory::scales().size(); ++i)
            if (juce::String (Theory::scales()[(size_t) i].name) == name) found.add (i);
    if (! found.isEmpty()) x.scaleIndex = found[r.nextInt (found.size())];
    x.bpm = std::round (m.bpmLo + r.nextFloat() * (float) (m.bpmHi - m.bpmLo));
    if (m.progressions.empty()) return x;

    // Only progressions whose chords all have a perfect fifth in the chosen scale (no accidental
    // diminished / augmented chords, e.g. IV in Lydian or VI in Dorian). Pentatonic / hexatonic scales
    // use their own stacked sonorities and a scale whose tonic has no perfect fifth keeps the mood's own.
    const auto& sc = Theory::scales()[(size_t) x.scaleIndex];
    juce::StringArray fitting;
    for (auto* prog : m.progressions)
        if (progressionIsConsonant (sc, prog)) fitting.add (prog);
    if (! fitting.isEmpty()) { x.progression = fitting[r.nextInt (fitting.size())]; return x; }
    if (sc.steps.size() >= 7 && fifthAbove (sc, 0))
    {
        // build one from the consonant degrees: i x i y
        static const char* up[] = { "I", "II", "III", "IV", "V", "VI", "VII" };
        static const char* lo[] = { "i", "ii", "iii", "iv", "v", "vi", "vii" };
        juce::Array<int> ok;
        for (int d : { 3, 4, 5, 6, 1, 2 }) if (fifthAbove (sc, d)) ok.add (d);
        auto name = [&sc] (int d) { const auto ch = Theory::diatonicChord (sc, d, false); return juce::String (((ch[1] - ch[0] + 12) % 12) == 4 ? up[d] : lo[d]); };
        if (ok.size() >= 1)
        {
            const int a = ok[r.nextInt (ok.size())], b = ok[r.nextInt (ok.size())];
            x.progression = name (0) + " " + name (a) + " " + name (0) + " " + name (b);
            return x;
        }
    }
    x.progression = m.progressions[(size_t) r.nextInt ((int) m.progressions.size())];
    return x;
}

namespace
{
    constexpr double eps = 1.0e-6;

    /** One melodic event, in scale degrees relative to the key's tonic. */
    struct Ev
    {
        double t = 0, dur = 1;
        int deg = 0;
        bool phraseEnd = false, cadence = false;
        float velAdj = 0;
        int octave = 0;
    };

    std::vector<double> fitBar (const std::vector<double>& cell, double bpb)
    {
        std::vector<double> out;
        double s = 0;
        for (size_t i = 0; s < bpb - eps && i < 64; ++i)
        {
            double d = cell[i % cell.size()];
            if (s + d > bpb) d = bpb - s;
            out.push_back (d);
            s += d;
        }
        return out;
    }

    /** Rhythm of `bars` bars from the feel's cells; the last note of the span is at least a beat long. */
    std::vector<double> rhythmFor (const Feel& f, float density, double bpb, int bars, juce::Random& r)
    {
        const auto& cells = (density < 0.45f || f.busy.empty()) ? f.light : f.busy;
        std::vector<double> out;
        for (int b = 0; b < bars; ++b)
        {
            auto bar = fitBar (cells[(size_t) r.nextInt ((int) cells.size())], bpb);
            out.insert (out.end(), bar.begin(), bar.end());
        }
        while (out.size() > 1 && out.back() < 1.0 - eps)
        {
            const double d = out.back();
            out.pop_back();
            out.back() += d;
        }
        return out;
    }

    double contourAt (Contour c, double pos, int i)
    {
        constexpr double pi = 3.14159265358979;
        switch (c)
        {
            case Arch:   return -0.25 + 1.05 * std::sin (pi * pos);
            case Rise:   return -0.5 + 1.25 * pos;
            case Fall:   return 0.8 - 1.3 * pos;
            case Wave:   return 0.55 * std::sin (2.0 * pi * pos * 1.5);
            case Pulse:  return 0.0;
            case Zigzag: return (i % 2 == 0 ? -0.35 : 0.55) + 0.2 * std::sin (pi * pos);
            case Sigh:   { const double q = std::fmod (pos * 4.0, 1.0); return 0.6 - q * 0.9; }
        }
        return 0.0;
    }

    /** Degrees for a rhythm: a guided walk towards the contour. */
    std::vector<int> walk (const Feel& f, const std::vector<double>& rhythm, int startDeg, int amp, bool invert, juce::Random& r)
    {
        std::vector<int> degs;
        double total = 0;
        for (auto d : rhythm) total += d;
        double t = 0;
        int cur = startDeg;
        for (size_t i = 0; i < rhythm.size(); ++i)
        {
            if (i > 0)
            {
                const double pos = t / juce::jmax (eps, total);
                double cv = contourAt (f.contour, pos, (int) i);
                if (invert) cv = -cv;
                const int target = (int) std::round (cv * amp);
                if (f.contour == Pulse)
                {
                    const float x = r.nextFloat();
                    cur = startDeg + (x < 0.25f ? 1 : x < 0.35f ? -1 : 0);
                }
                else
                {
                    const int dir = target > cur ? 1 : target < cur ? -1 : (r.nextBool() ? 1 : -1);
                    if (r.nextFloat() < f.step) cur += dir;
                    else cur += dir * (2 + r.nextInt (juce::jmax (1, f.leap - 1)));
                }
                cur = juce::jlimit (-amp - 2, amp + 3, cur);
            }
            degs.push_back (cur);
            t += rhythm[i];
        }
        return degs;
    }

    void append (std::vector<Ev>& out, double t0, const std::vector<double>& rhythm, const std::vector<int>& degs, int shift = 0)
    {
        double t = t0;
        for (size_t i = 0; i < rhythm.size(); ++i)
        {
            Ev e;
            e.t = t;
            e.dur = rhythm[i];
            e.deg = degs[i] + shift;
            out.push_back (e);
            t += rhythm[i];
        }
    }

    int nearestChordTone (const Clip& c, double beat, int pitch)
    {
        const auto chord = Theory::diatonicChord (c.scale(), c.degreeAtBeat (beat + 1.0e-4), false);
        int best = pitch, bestD = 99;
        for (int o = -3; o <= 3; ++o)
            for (auto iv : chord)
            {
                const int cand = c.rootMidi() + iv + o * 12;
                if (std::abs (cand - pitch) < bestD) { bestD = std::abs (cand - pitch); best = cand; }
            }
        return best;
    }

    int chordDegree (const Clip& c, double beat) { return c.degreeAtBeat (beat + 1.0e-4); }

    /** Root, third, fifth, seventh of the chord at `beat` (also right in pentatonic / hexatonic scales),
        the root in the octave of `octaveRoot` (a pitch with the key's pitch class). */
    std::array<int, 4> chordTones (const Clip& c, double beat, int octaveRoot)
    {
        const auto ch = Theory::diatonicChord (c.scale(), chordDegree (c, beat), true);
        std::array<int, 4> t {};
        for (int i = 0; i < 4; ++i) t[(size_t) i] = octaveRoot + ch[(size_t) juce::jmin (i, (int) ch.size() - 1)] + (i >= (int) ch.size() ? 12 : 0);
        if (t[0] - octaveRoot >= 7) for (auto& x : t) x -= 12;   // keep the chord root within a fifth of the key root
        return t;
    }

    /** Turn events into notes with the feel: chord tones on the beats, chromatic colour, swing,
        dynamics, articulation and breaths. Then the accompaniment. */
    void realise (Clip& c, const std::vector<Ev>& evs, const Feel& f, const GenParams& p)
    {
        juce::Random presence (p.seed * 7919 + 41), colour (p.seed * 104729 + 43), vel (p.seed * 15485863 + 47);
        const float d = juce::jlimit (0.0f, 1.0f, p.density);
        const auto& sc = c.scale();
        const int base = c.rootMidi() + f.registerShift;
        const double bpb = c.beatsPerBar();
        int prevPitch = -1;
        std::vector<Note> mel;

        for (size_t i = 0; i < evs.size(); ++i)
        {
            const auto& e = evs[i];
            const bool onBeat = std::fmod (e.t + eps, 1.0) < 2 * eps;
            const bool downbeat = std::fmod (e.t + eps, bpb) < 2 * eps;
            const float roll = presence.nextFloat();
            const float c1 = colour.nextFloat(), c2 = colour.nextFloat();
            const float vr = vel.nextFloat();

            // density: weak notes thin out (never the first or the end of a phrase)
            if (i > 0 && ! onBeat && ! e.phraseEnd && roll > 0.45f + d * 0.7f) continue;

            int pitch = Theory::degreeToPitch (base, sc, e.deg) + 12 * e.octave;
            if (onBeat || e.cadence) pitch = nearestChordTone (c, e.t, pitch - f.registerShift) + f.registerShift;
            else if (prevPitch >= 0 && c1 < f.tritone) pitch = prevPitch + (c2 < 0.5f ? 6 : -6);
            else if (c1 < f.tritone + f.chromatic * 0.45f) pitch += c2 < 0.5f ? 1 : -1;   // chromatic neighbour

            double t = e.t, len = e.dur;
            if (f.swing > 0 && std::abs (std::fmod (t + eps, 1.0) - 0.5) < 2 * eps)
            {
                t += f.swing * 0.5;
                len -= f.swing * 0.5;
                if (! mel.empty() && std::abs (mel.back().end() - e.t) < 1.0e-3) mel.back().length += f.swing * 0.5;
            }

            // chromatic approach from a semitone away, stolen from the previous note's tail
            if (! mel.empty() && onBeat && c2 < f.chromatic && mel.back().length >= 0.5 + eps
                && std::abs (mel.back().end() - t) < 0.3)
            {
                Note a = mel.back();
                mel.back().length -= 0.25;
                a.start = t - 0.25;
                a.length = 0.25;
                a.pitch = pitch + (mel.back().pitch < pitch ? -1 : 1);
                a.velocity = juce::jlimit (0.15f, 1.0f, a.velocity * 0.82f);
                mel.push_back (a);
            }

            if (e.phraseEnd && presence.nextFloat() < f.breath) len = juce::jmax (0.25, len - juce::jmin (0.75, len * 0.4));

            const double pos = t / juce::jmax (eps, c.lengthBeats);
            Note n;
            n.pitch = juce::jlimit (12, 120, pitch);
            n.start = t;
            n.length = juce::jmax (0.1, (e.cadence ? len : len * f.lengthMul));
            n.velocity = juce::jlimit (0.12f, 1.0f, f.velocity + (vr - 0.5f) * 2.0f * f.velSpread
                                                    + (downbeat ? f.accent : onBeat ? f.accent * 0.4f : 0.0f)
                                                    + f.crescendo * ((float) pos - 0.5f) + e.velAdj);
            mel.push_back (n);
            prevPitch = n.pitch;
        }
        c.notes.insert (c.notes.end(), mel.begin(), mel.end());

        // ---- accompaniment, one bar at a time
        if (f.accomp == NoAccomp) return;
        juce::Random acc (p.seed * 32452843 + 53);
        const int low = c.rootMidi() - 12;
        for (int bar = 0; bar < c.numBars(); ++bar)
        {
            const double bt = bar * bpb;
            if (acc.nextFloat() > 0.3f + d * 0.6f) continue;
            const int cd = chordDegree (c, bt);
            auto add = [&c] (int pitch, double start, double len, float v)
            {
                Note n;
                n.pitch = juce::jlimit (12, 120, pitch);
                n.start = start;
                n.length = len;
                n.velocity = v;
                c.notes.push_back (n);
            };
            const auto tones = chordTones (c, bt, low);
            const int root = tones[0], third = tones[1], fifth = tones[2];
            switch (f.accomp)
            {
                case Pad:       add (root, bt, bpb, 0.34f); add (third, bt, bpb, 0.28f); add (fifth, bt, bpb, 0.3f); break;
                case OpenFifth: add (root, bt, bpb, 0.4f); add (fifth, bt, bpb, 0.36f); break;
                case Pulse8:
                    for (double x = 0; x < bpb - eps; x += 0.5)
                        add (root - 12 * (x < eps ? 1 : 0), bt + x, 0.3, std::fmod (x, 1.0) < eps ? 0.46f : 0.34f);
                    break;
                case TritoneDrone:
                    add (root - 12, bt, bpb, 0.36f);
                    if (bar % 2 == 1) add (root - 6, bt + bpb * 0.5, bpb * 0.5, 0.26f);
                    break;
                case LowCluster:
                    if (bar % 2 == 0 || acc.nextFloat() < 0.4f)
                    {
                        add (root - 12, bt, 1.5, 0.72f);
                        add (root - 11, bt, 1.5, 0.6f);
                        add (root - 6, bt, 1.5, 0.55f);
                    }
                    break;
                case OomPah:
                    for (double x = 0; x < bpb - eps; x += 1.0)
                    {
                        if (std::fmod (x, 2.0) < eps) add (x < eps ? root - 12 : fifth - 12, bt + x, 0.5, 0.46f);
                        else { add (third + 12, bt + x, 0.35, 0.32f); add (fifth + 12, bt + x, 0.35, 0.3f); }
                    }
                    break;
                case Broken:
                {
                    const int pat[] = { root, fifth, root + 12, fifth };
                    int k = 0;
                    for (double x = 0; x < bpb - eps; x += 0.5, ++k) add (pat[k % 4], bt + x, 0.5, k % 4 == 0 ? 0.36f : 0.28f);
                    break;
                }
                default: break;
            }
        }
    }

    int amplitude (const Clip& c, float range)
    {
        const int octaves = Generator::rangeOctaves (range);
        const int size = (int) c.scale().steps.size();
        return juce::jmax (3, (int) std::round (size * (0.45 + 0.35 * (octaves - 1))));
    }

    /** A line from startDeg to endDeg over `beats` (phrases): rhythm from the feel, the contour as a
        bump on the straight path, a few neighbour notes; the last note lands on endDeg and breathes. */
    std::vector<Ev> line (const Feel& f, double t0, int bars, double bpb, int startDeg, int endDeg, int amp, float density,
                          juce::Random& r, bool cadence)
    {
        auto rhythm = rhythmFor (f, density, bpb, bars, r);
        std::vector<Ev> out;
        double total = 0;
        for (auto d : rhythm) total += d;
        double t = 0;
        for (size_t i = 0; i < rhythm.size(); ++i)
        {
            const double pos = t / juce::jmax (eps, total);
            double straight = startDeg + (endDeg - startDeg) * pos;
            double bump = 0;
            if (f.contour == Arch) bump = std::sin (3.14159265 * pos) * amp * 0.45;
            else if (f.contour == Wave) bump = std::sin (6.2831853 * pos * 1.5) * amp * 0.3;
            else if (f.contour == Zigzag) bump = (i % 2 == 0 ? -1 : 1) * 1.5;
            else if (f.contour == Sigh) bump = (1.0 - std::fmod (pos * 4.0, 1.0)) * 2.0;
            int deg = (int) std::round (straight + bump);
            if (i > 0 && i + 1 < rhythm.size() && r.nextFloat() > f.step) deg += r.nextBool() ? 1 : -1;
            Ev e;
            e.t = t0 + t;
            e.dur = rhythm[i];
            e.deg = i + 1 == rhythm.size() ? endDeg : deg;
            e.phraseEnd = i + 1 == rhythm.size();
            e.cadence = cadence && e.phraseEnd;
            out.push_back (e);
            t += rhythm[i];
        }
        return out;
    }
} // namespace

// ============================================================ Theme: a memorable idea, stated and developed
void writeTheme (Clip& c, const GenParams& p)
{
    const auto& f = moods()[(size_t) juce::jlimit (0, (int) moods().size() - 1, p.style)];
    juce::Random rr (p.seed * 1299709 + 5), pr (p.seed * 104729 + 3);
    const double bpb = c.beatsPerBar();
    const int bars = c.numBars();
    const int ideaBars = bars >= 8 ? 2 : 1;   // 4 bars: A A' B A'' one bar each; 8 bars: two bars each
    const int units = (bars + ideaBars - 1) / ideaBars;
    const int amp = amplitude (c, p.range);

    const auto rhythmA = rhythmFor (f, p.density, bpb, ideaBars, rr);
    const int start = f.contour == Fall ? 4 : f.contour == Rise ? -2 : (pr.nextBool() ? 0 : 2);
    const auto degA = walk (f, rhythmA, start, amp, false, pr);
    const auto rhythmB = rhythmFor (f, juce::jmin (1.0f, p.density + 0.15f), bpb, ideaBars, rr);
    const auto degB = walk (f, rhythmB, start + 2, amp, f.contour != Pulse, pr);

    std::vector<Ev> evs;
    for (int u = 0; u < units; ++u)
    {
        const double t0 = u * ideaBars * bpb;
        const bool last = u == units - 1;
        // form: A A' B A'' (two units: A A''; three: A A' A'')
        int k = units <= 2 ? (u == 0 ? 0 : 3) : (last ? 3 : (units == 3 ? u : u % 4));
        if (f.contour == Pulse) k = last ? 3 : 0;   // an ostinato that climbs a step every statement
        const size_t before = evs.size();
        switch (k)
        {
            case 1:  append (evs, t0, rhythmA, degA, f.sequence); break;                 // A': sequenced
            case 2:  append (evs, t0, rhythmB, degB); break;                             // B: contrast
            default: append (evs, t0, rhythmA, degA, f.contour == Pulse ? f.sequence * u : 0); break;   // A, A''
        }
        // drop what spills past the clip, then close the statement
        while (evs.size() > before && evs.back().t >= c.lengthBeats - eps) evs.pop_back();
        if (evs.size() > before)
        {
            auto& e = evs.back();
            e.dur = juce::jmin (e.dur, c.lengthBeats - e.t);
            e.phraseEnd = true;
            if (k == 3 || last) { e.deg = f.contour == Pulse ? e.deg : 0; e.cadence = true; }
            if (k == 1) e.velAdj = 0.04f;
        }
    }
    realise (c, evs, f, p);
}

// ============================================================ Groove: a riff on the chord roots
void writeGroove (Clip& c, const GenParams& p)
{
    const auto& g = grooves()[(size_t) juce::jlimit (0, (int) grooves().size() - 1, p.style)];
    juce::Random presence (p.seed * 7919 + 61), vr (p.seed * 104729 + 67);
    const float d = juce::jlimit (0.0f, 1.0f, p.density);
    const auto& sc = c.scale();
    const double bpb = c.beatsPerBar();
    const int steps = juce::jmax (1, (int) std::round (bpb * 4.0));
    const juce::String pat (g.pattern);
    const int len = pat.length();
    const int octaves = Generator::rangeOctaves (p.range);
    const int low = c.rootMidi() - 12 + g.registerShift;
    int rCount = 0;

    for (int bar = 0; bar < c.numBars(); ++bar)
    {
        const double bt = bar * bpb;
        const int cd = chordDegree (c, bt);
        const bool fill = g.fills && c.numBars() >= 2 && bar % 4 == 3 && d > 0.35f && steps >= 8;
        for (int s = 0; s < steps; ++s)
        {
            juce::juce_wchar ch = pat[s % len];
            if (fill && s >= steps - 4) ch = juce::String ("1358")[s - (steps - 4)];
            if (ch == '.' || ch == '-') continue;
            int ties = 0;
            while (s + 1 + ties < steps && pat[(s + 1 + ties) % len] == '-' && ! (fill && s + 1 + ties >= steps - 4)) ++ties;

            const bool beat = s % 4 == 0;
            const float roll = presence.nextFloat();
            if (! beat && ch != 'R' && roll > 0.3f + d * 0.8f) continue;

            std::vector<int> pitches;
            auto deg = [&] (int x) { return Theory::degreeToPitch (low, sc, cd + x); };
            const auto tones = chordTones (c, bt, low);
            switch (ch)
            {
                case 'R': case 'r': case 'g': case '1':
                {
                    int pp = tones[0];
                    if (ch == 'r' && octaves >= 3 && (++rCount % 2 == 0)) pp += 12;
                    pitches.push_back (pp);
                    break;
                }
                case 'b': pitches.push_back (tones[0] - 12); break;
                case '8': pitches.push_back (tones[0] + 12); break;
                case '2': pitches.push_back (deg (1)); break;
                case '3': pitches.push_back (tones[1]); break;
                case '4': pitches.push_back (deg (3)); break;
                case '5': pitches.push_back (tones[2]); break;
                case '6': pitches.push_back (deg (5)); break;
                case '7': pitches.push_back (tones[3]); break;
                case '*': pitches = { tones[0] + 12, tones[1] + 12, tones[2] + 12 }; break;
                default: break;
            }
            if (pitches.empty()) continue;

            double t = bt + s * 0.25;
            double l = (1 + ties) * 0.25;
            if (g.swing > 0)
            {
                if (s % 4 == 2) { t += g.swing * 0.5; l -= g.swing * 0.5; }
                else if (s % 4 == 3) { t += g.swing * 0.25; }
            }
            float v = s == 0 ? 0.95f : beat ? 0.82f : s % 2 == 0 ? 0.7f : 0.6f;
            if (ch == 'R') v += 0.08f;
            if (ch == 'g') v = 0.4f;
            if (ch == '*') v -= 0.1f;
            if (fill && s >= steps - 4) v = 0.62f + 0.08f * (float) (s - (steps - 4));
            v += (vr.nextFloat() - 0.5f) * 0.1f;
            for (auto pp : pitches)
            {
                Note n;
                n.pitch = juce::jlimit (12, 120, pp);
                n.start = t;
                n.length = juce::jmax (0.08, l * g.lengthMul);
                n.velocity = juce::jlimit (0.15f, 1.0f, v);
                c.notes.push_back (n);
            }
        }
    }
}

// ============================================================ Phrase: whole sentences with cadences
void writePhrase (Clip& c, const GenParams& p)
{
    const auto& ps = phraseStyles()[(size_t) juce::jlimit (0, (int) phraseStyles().size() - 1, p.style)];
    const auto& f = ps.feel;
    juce::Random r (p.seed * 1299709 + 77);
    const double bpb = c.beatsPerBar();
    const int bars = c.numBars();
    const int amp = amplitude (c, p.range);
    const int top = (int) c.scale().steps.size();   // the tonic an octave up
    std::vector<Ev> evs;
    auto add = [&evs] (const std::vector<Ev>& v) { evs.insert (evs.end(), v.begin(), v.end()); };
    auto shifted = [] (std::vector<Ev> v, double dt, int ddeg, int oct, float dv)
    {
        for (auto& e : v) { e.t += dt; e.deg += ddeg; e.octave += oct; e.velAdj += dv; }
        return v;
    };

    switch (ps.kind)
    {
        case QuestionReply:
        case BalladPeriod:
        {
            const int pb = juce::jmin (bars, ps.kind == BalladPeriod ? 4 : 2);
            for (int b = 0, i = 0; b < bars; b += pb, ++i)
            {
                const int n = juce::jmin (pb, bars - b);
                const bool question = i % 2 == 0 && b + n < bars;
                if (question) add (line (f, b * bpb, n, bpb, r.nextBool() ? 0 : 2, 4, amp, p.density, r, false));
                else
                {
                    // the reply starts like the question, then turns home
                    std::vector<Ev> q;
                    for (auto& e : evs) if (e.t >= (b - pb) * bpb - eps && e.t < (b - pb) * bpb + n * bpb * 0.5 - eps) q.push_back (e);
                    double t = b * bpb;
                    if (! q.empty() && i > 0)
                    {
                        auto head = shifted (q, pb * bpb, 0, 0, 0.0f);
                        for (auto& e : head) e.phraseEnd = e.cadence = false;
                        add (head);
                        t = b * bpb + n * bpb * 0.5;
                    }
                    const int rest = juce::jmax (1, (int) std::round ((b * bpb + n * bpb - t) / bpb));
                    const int from = evs.empty() ? 2 : evs.back().deg;
                    auto tail = line (f, t, rest, bpb, from, 0, amp, p.density, r, true);
                    while (! tail.empty() && tail.back().t >= (b + n) * bpb - eps) tail.pop_back();
                    if (! tail.empty()) { tail.back().deg = 0; tail.back().phraseEnd = tail.back().cadence = true; }
                    add (tail);
                }
            }
            break;
        }
        case Sentence:
        {
            for (int b = 0; b < bars; b += 4)
            {
                const int n = juce::jmin (4, bars - b);
                if (n < 4) { add (line (f, b * bpb, n, bpb, 2, 0, amp, p.density, r, true)); break; }
                auto idea = line (f, b * bpb, 1, bpb, 0, 2, amp, juce::jmax (0.0f, p.density - 0.2f), r, false);
                add (idea);
                add (shifted (idea, bpb, 1, 0, 0.04f));                                                     // repetition, a step up
                add (line (f, (b + 2) * bpb, 2, bpb, 4, 0, amp, juce::jmin (1.0f, p.density + 0.25f), r, true)); // continuation + cadence
            }
            break;
        }
        case RisingLine:
        case FallingLine:
        {
            const bool up = ps.kind == RisingLine;
            for (int b = 0, i = 0; b < bars; b += 2, ++i)
            {
                const int n = juce::jmin (2, bars - b);
                const bool last = b + n >= bars;
                const int from = up ? -2 + (i % 2) * 2 : top + (i % 2 ? -2 : 0);
                const int to = up ? (last ? top : 4) : (last ? 0 : 2);
                add (line (f, b * bpb, n, bpb, from, to, amp, p.density, r, last));
            }
            break;
        }
        case LongBreath:
        {
            for (int b = 0; b < bars; b += 4)
            {
                const int n = juce::jmin (4, bars - b);
                add (line (f, b * bpb, n, bpb, 0, b + n >= bars ? 0 : 4, amp, juce::jmax (0.0f, p.density - 0.3f), r, b + n >= bars));
            }
            break;
        }
        case Sequence:
        {
            auto fig = line (f, 0, 1, bpb, 4, 2, amp, p.density, r, false);
            for (auto& e : fig) e.phraseEnd = false;
            for (int b = 0; b < bars; ++b)
            {
                if (b == bars - 1 && bars > 1) { add (line (f, b * bpb, 1, bpb, 1, 0, amp, 0.0f, r, true)); break; }
                add (shifted (fig, b * bpb, -b, 0, -0.03f * (float) b));
            }
            break;
        }
        case Echo:
        {
            for (int b = 0, i = 0; b < bars; b += 2, ++i)
            {
                const int n = juce::jmin (2, bars - b);
                if (i % 2 == 0 || evs.empty())
                    add (line (f, b * bpb, n, bpb, 0, i % 4 == 2 ? 2 : 4, amp, p.density, r, false));
                else
                {
                    std::vector<Ev> call;
                    for (auto& e : evs) if (e.t >= (b - 2) * bpb - eps && e.t < (b - 2 + n) * bpb - eps) call.push_back (e);
                    auto echo = shifted (call, 2 * bpb, 0, 1, -0.18f);
                    if (! echo.empty()) { echo.back().deg = b + n >= bars ? 0 : echo.back().deg; echo.back().cadence = b + n >= bars; }
                    add (echo);
                }
            }
            break;
        }
    }
    std::vector<Ev> kept;
    for (auto& e : evs)
        if (e.t < c.lengthBeats - eps) { kept.push_back (e); kept.back().dur = juce::jmin (e.dur, c.lengthBeats - e.t); }
    std::sort (kept.begin(), kept.end(), [] (const Ev& a, const Ev& b) { return a.t < b.t; });
    realise (c, kept, f, p);
}
} // namespace arp::ExtraModes
