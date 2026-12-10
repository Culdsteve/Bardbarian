#include "Transforms.h"

namespace arp::Transforms
{
namespace
{
    template <typename Fn>
    void forTargets (Clip& c, Fn&& fn)
    {
        const bool sel = c.anySelected();
        for (auto& n : c.notes)
            if (! sel || n.selected) fn (n);
    }

    double wrap (double t, double len)
    {
        if (len <= 0) return t;
        t = std::fmod (t, len);
        return t < 0 ? t + len : t;
    }
}

void quantize (Clip& c, double grid, float strength)
{
    if (grid <= 0) return;
    forTargets (c, [&] (Note& n)
    {
        const double q = std::round (n.start / grid) * grid;
        n.start += (q - n.start) * strength;
        const double ql = juce::jmax (grid, std::round (n.length / grid) * grid);
        n.length += (ql - n.length) * strength;
    });
    for (auto& n : c.notes) n.start = wrap (n.start, c.lengthBeats);
    c.clampToLength();
}

void humanize (Clip& c, juce::Random& r, float amount)
{
    const double g = c.grid;
    forTargets (c, [&] (Note& n)
    {
        n.start = juce::jmax (0.0, n.start + (r.nextFloat() - 0.5) * g * 0.35 * amount);
        n.length = juce::jmax (g * 0.25, n.length * (1.0 + (r.nextFloat() - 0.5) * 0.3 * amount));
        n.velocity = juce::jlimit (0.1f, 1.0f, n.velocity + (r.nextFloat() - 0.5f) * 0.3f * amount);
    });
    c.clampToLength();
}

void randomLengths (Clip& c, juce::Random& r)
{
    const double g = c.grid;
    static const double mult[] = { 0.25, 0.5, 0.75, 1.0, 1.5, 2.0, 3.0, 4.0, 6.0, 8.0 };
    forTargets (c, [&] (Note& n)
    {
        n.length = juce::jmax (g * 0.5, std::round (g * mult[r.nextInt (10)] / (g * 0.5)) * g * 0.5);
    });
    c.clampToLength();
}

void slideRandom (Clip& c, juce::Random& r)
{
    const double g = c.grid;
    forTargets (c, [&] (Note& n)
    {
        const int steps = (1 + r.nextInt (8)) * (r.nextBool() ? 1 : -1);
        n.start = wrap (n.start + steps * g, c.lengthBeats);
    });
    c.clampToLength();
}

void scatterPitch (Clip& c, juce::Random& r)
{
    const auto& sc = c.scale();
    forTargets (c, [&] (Note& n)
    {
        const int deg = Theory::pitchToDegree (c.rootMidi(), sc, n.pitch);
        const int jump = (1 + r.nextInt (4)) * (r.nextBool() ? 1 : -1);
        n.pitch = juce::jlimit (0, 127, Theory::degreeToPitch (c.rootMidi(), sc, deg + jump));
    });
    c.clampToLength();
}

void moveTime (Clip& c, int steps)
{
    forTargets (c, [&] (Note& n) { n.start = wrap (n.start + steps * c.grid, c.lengthBeats); });
    c.clampToLength();
}

void moveScale (Clip& c, int degrees)
{
    const auto& sc = c.scale();
    forTargets (c, [&] (Note& n)
    {
        const int snapped = Theory::snapToScale (n.pitch, c.key, sc);
        const int deg = Theory::pitchToDegree (c.rootMidi(), sc, snapped);
        n.pitch = juce::jlimit (0, 127, Theory::degreeToPitch (c.rootMidi(), sc, deg + degrees));
    });
    c.clampToLength();
}

void selectAll (Clip& c, bool s) { for (auto& n : c.notes) n.selected = s; }

void deleteSelected (Clip& c)
{
    c.notes.erase (std::remove_if (c.notes.begin(), c.notes.end(), [] (const Note& n) { return n.selected; }), c.notes.end());
}

void duplicateSelected (Clip& c)
{
    std::vector<Note> sel;
    double minS = 1e9, maxE = 0;
    for (auto& n : c.notes) if (n.selected) { sel.push_back (n); minS = juce::jmin (minS, n.start); maxE = juce::jmax (maxE, n.end()); }
    if (sel.empty()) return;
    for (auto& n : c.notes) n.selected = false;
    const double off = std::ceil ((maxE - minS) / c.grid - 1e-6) * c.grid;
    for (auto n : sel) { n.start += off; n.selected = true; c.notes.push_back (n); }
    c.clampToLength();
}

void conformTo (Clip& c, int key, int scaleIndex)
{
    int delta = key - c.key;
    if (delta > 6) delta -= 12;
    if (delta < -6) delta += 12;
    c.key = key;
    c.scaleIndex = scaleIndex;
    for (auto& n : c.notes)
        n.pitch = juce::jlimit (0, 127, Theory::snapToScale (n.pitch + delta, key, c.scale()));
    for (auto& n : c.bass)
        n.pitch = juce::jlimit (0, 127, Theory::snapToScale (n.pitch + delta, key, c.scale()));
}

Clip chain (const std::vector<Clip>& clips, const std::vector<int>& repeats)
{
    Clip out;
    if (clips.empty()) return out;
    out = clips.front();
    out.notes.clear();
    out.bass.clear();
    out.drums.clear();
    out.section = -1;  // a chained pattern spans several song sections
    double t = 0.0;
    juce::StringArray names;
    for (size_t i = 0; i < clips.size(); ++i)
    {
        Clip c = clips[i];
        conformTo (c, out.key, out.scaleIndex);
        const int reps = i < repeats.size() ? juce::jmax (1, repeats[i]) : 1;
        for (int r = 0; r < reps; ++r)
        {
            for (auto n : c.notes) { n.start += t; n.selected = false; out.notes.push_back (n); }
            for (auto n : c.bass)  { n.start += t; n.selected = false; out.bass.push_back (n); }
            for (auto n : c.drums) { n.start += t; n.selected = false; out.drums.push_back (n); }
            t += c.lengthBeats;
        }
        names.addIfNotAlreadyThere (c.name);
    }
    out.lengthBeats = t;
    out.bpm = clips.front().bpm;
    out.name = clips.front().name + (clips.size() > 1 ? " Saga" : "");
    out.clampToLength();
    return out;
}
void transposeOctave (Clip& c, int octaves)
{
    const bool any = c.anySelected();
    for (auto& n : c.notes)
        if (! any || n.selected) n.pitch = juce::jlimit (0, 127, n.pitch + 12 * octaves);
}

void randomizeVelocities (Clip& c, juce::Random& r)
{
    const bool any = c.anySelected();
    const double bpb = c.beatsPerBar();
    const float base = 0.5f + r.nextFloat() * 0.2f, spread = 0.15f + r.nextFloat() * 0.25f;
    for (auto& n : c.notes)
    {
        if (any && ! n.selected) continue;
        float v = base + (r.nextFloat() * 2.0f - 1.0f) * spread * 0.5f;
        if (std::abs (std::fmod (n.start + 1.0e-6, 1.0)) < 2.0e-6) v += 0.1f;   // on the beat
        if (std::abs (std::fmod (n.start + 1.0e-6, bpb)) < 2.0e-6) v += 0.08f;  // downbeat
        n.velocity = juce::jlimit (0.15f, 1.0f, v);
    }
}

void randomizeGates (Clip& c, juce::Random& r)
{
    static const float feels[] = { 0.35f, 0.55f, 0.8f, 1.0f, 1.3f };   // staccato .. legato
    const float feel = feels[r.nextInt (5)];
    const bool any = c.anySelected();
    for (auto& n : c.notes)
    {
        if (any && ! n.selected) continue;
        float g = feel * (0.75f + r.nextFloat() * 0.5f);
        if (r.nextFloat() < 0.15f) g = feels[r.nextInt (5)];             // the odd surprise
        n.gate = juce::jlimit (0.1f, 2.0f, g);
    }
}

void transposeForExport (Clip& c, int key, int octaves)
{
    int delta = 0;
    if (key >= 0 && key < 12)
    {
        delta = ((key - c.key) % 12 + 12) % 12;
        if (delta > 6) delta -= 12;            // nearest instance of the key
        c.key = key;
    }
    delta += 12 * juce::jlimit (-4, 4, octaves);
    if (delta == 0) return;
    for (auto& n : c.notes) n.pitch = juce::jlimit (0, 127, n.pitch + delta);
    for (auto& n : c.bass)  n.pitch = juce::jlimit (0, 127, n.pitch + delta);
}

juce::StringArray noteLengthNames()
{
    return { "Free", "1/1", "1/2", "1/4.", "1/4", "1/4 T", "1/8.", "1/8", "1/8 T", "1/16", "1/16 T", "1/32", "Legato" };
}

double noteLengthBeats (int index)
{
    static const double beats[] = { 0.0, 4.0, 2.0, 1.5, 1.0, 2.0 / 3.0, 0.75, 0.5, 1.0 / 3.0, 0.25, 1.0 / 6.0, 0.125, -1.0 };
    return index >= 0 && index < (int) std::size (beats) ? beats[index] : 0.0;
}

static void setLengths (std::vector<Note>& notes, double len, double clipLen)
{
    if (notes.empty()) return;
    std::stable_sort (notes.begin(), notes.end(), [] (const Note& a, const Note& b) { return a.start < b.start; });
    for (size_t i = 0; i < notes.size(); ++i)
    {
        auto& n = notes[i];
        double l = len;
        if (len < 0)   // legato: until the next onset (chord notes share the next onset), the last one to the clip end
        {
            double next = clipLen;
            for (size_t j = i + 1; j < notes.size(); ++j)
                if (notes[j].start > n.start + 1.0e-6) { next = notes[j].start; break; }
            l = next - n.start;
        }
        n.length = juce::jlimit (1.0 / 64.0, juce::jmax (1.0 / 64.0, clipLen - n.start), l);
    }
}

void setNoteLength (Clip& c, int index, bool includeBass)
{
    const double len = noteLengthBeats (index);
    if (len == 0.0) return;   // Free: keep the lengths as they are
    setLengths (c.notes, len, c.lengthBeats);
    if (includeBass) setLengths (c.bass, len, c.lengthBeats);
    c.sortNotes();
}

void barRange (const Clip& c, int bar, double& b0, double& b1)
{
    const double bpb = c.beatsPerBar();
    b0 = juce::jlimit (0.0, c.lengthBeats, bar * bpb);
    b1 = juce::jlimit (b0, c.lengthBeats, (bar + 1) * bpb);
}

static void replaceRange (std::vector<Note>& dst, const std::vector<Note>& src, double b0, double b1)
{
    dst.erase (std::remove_if (dst.begin(), dst.end(), [b0, b1] (const Note& n) { return n.start >= b0 - 1.0e-9 && n.start < b1 - 1.0e-9; }),
               dst.end());
    for (auto n : src)
        if (n.start >= b0 - 1.0e-9 && n.start < b1 - 1.0e-9)
        {
            n.length = juce::jmax (1.0 / 64.0, juce::jmin (n.length, b1 - n.start));
            dst.push_back (n);
        }
}

Clip mergeBar (const Clip& before, const Clip& after, int bar)
{
    if (bar < 0) return after;
    Clip out = before;
    double b0, b1;
    barRange (before, bar, b0, b1);
    if (b1 <= b0) return out;
    replaceRange (out.notes, after.notes, b0, b1);
    replaceRange (out.bass, after.bass, b0, b1);
    replaceRange (out.drums, after.drums, b0, b1);
    out.sortNotes();
    return out;
}

void applyInBar (Clip& c, int bar, const std::function<void (Clip&)>& fn)
{
    if (bar < 0) { fn (c); return; }
    double b0, b1;
    barRange (c, bar, b0, b1);
    if (b1 <= b0) return;
    auto cut = [b0, b1] (const std::vector<Note>& v)
    {
        std::vector<Note> o;
        for (auto n : v)
            if (n.start >= b0 - 1.0e-9 && n.start < b1 - 1.0e-9) { n.start -= b0; o.push_back (n); }
        return o;
    };
    Clip sub = c;
    sub.notes = cut (c.notes);
    sub.bass = cut (c.bass);
    sub.drums = cut (c.drums);
    sub.lengthBeats = b1 - b0;
    sub.progression = { c.degreeAtBeat (b0 + 1.0e-3) };
    const auto drumsIn = sub.drums;
    fn (sub);
    // note tools leave the drums alone (a clamp to the bar may shorten them); Clear does not
    bool drumsTouched = sub.drums.size() != drumsIn.size();
    for (size_t i = 0; ! drumsTouched && i < drumsIn.size(); ++i)
        drumsTouched = sub.drums[i].pitch != drumsIn[i].pitch || std::abs (sub.drums[i].start - drumsIn[i].start) > 1.0e-9;
    sub.clampToLength();
    for (auto* v : { &sub.notes, &sub.bass, &sub.drums })
        for (auto& n : *v) n.start += b0;
    Clip after = c;
    after.notes = sub.notes;
    after.bass = sub.bass;
    after.drums = sub.drums;
    auto drumsBefore = c.drums;
    c = mergeBar (c, after, bar);
    if (! drumsTouched) c.drums = std::move (drumsBefore);   // keep hits ringing over the bar line as they were
}

// ============================================================================ inversions
static std::vector<Note> firstBarFigure (const Clip& c)
{
    std::vector<Note> fig;
    const double bpb = c.beatsPerBar();
    for (auto& n : c.notes) if (n.start < bpb - 1.0e-9) fig.push_back (n);
    return fig;
}

juce::String inversionName (int inv)
{
    return inv <= 0 ? "root" : inv == 1 ? "1st" : "2nd";
}

std::vector<Note> invertedFigure (const Clip& c, int bar, int inv)
{
    std::vector<Note> out;
    const auto fig = firstBarFigure (c);
    if (fig.empty()) return out;
    const auto& sc = c.scale();
    const int N = juce::jmax (1, (int) sc.steps.size());
    const int root = c.rootMidi();
    const double bpb = c.beatsPerBar();
    const int r1 = c.degreeAtBeat (1.0e-3);
    const int rb = c.degreeAtBeat (bar * bpb + 1.0e-3);
    int shift = ((rb - r1) % N + N) % N;   // nearest instance of the bar's chord
    if (shift > N / 2) shift -= N;
    double mean1 = 0;
    for (auto& n : fig) mean1 += n.pitch;
    mean1 /= (double) fig.size();
    for (auto n : fig)
    {
        const int d = Theory::pitchToDegree (root, sc, n.pitch);
        const int cls = ((d - r1) % N + N) % N;   // 0 = chord root, 2 = third, 4 = fifth (in bar 1)
        int nd = d + shift;
        if ((inv >= 1 && cls == 0) || (inv >= 2 && cls == 2)) nd += N;   // up an octave
        n.pitch = Theory::degreeToPitch (root, sc, nd);
        n.start += bar * bpb;
        n.selected = false;
        out.push_back (n);
    }
    double mean = 0;
    for (auto& n : out) mean += n.pitch;
    mean /= (double) out.size();
    const int oct = (int) std::round ((mean - mean1) / 12.0);   // back to bar 1's register
    for (auto& n : out) n.pitch = juce::jlimit (0, 127, n.pitch - 12 * oct);
    return out;
}

std::vector<int> inversions (Clip& c, juce::Random& rng, int onlyBar)
{
    const int bars = c.numBars();
    std::vector<int> inv ((size_t) bars, -1);
    if (firstBarFigure (c).empty()) return inv;
    const double bpb = c.beatsPerBar();
    std::vector<Note> fresh;
    auto take = [&] (int bar, int k)
    {
        inv[(size_t) bar] = k;
        auto f = invertedFigure (c, bar, k);
        fresh.insert (fresh.end(), f.begin(), f.end());
    };
    if (onlyBar >= 0 && onlyBar < bars) take (onlyBar, onlyBar == 0 ? 1 + rng.nextInt (2) : rng.nextInt (3));
    else
    {
        int prev = 0;   // bar 1 is the root-position model
        for (int b = 1; b < bars; ++b)
        {
            const int k = (prev + 1 + rng.nextInt (2)) % 3;   // never the same as the bar before
            take (b, k);
            prev = k;
        }
    }
    // replace the rewritten bars
    c.notes.erase (std::remove_if (c.notes.begin(), c.notes.end(), [&] (const Note& n)
    {
        const int b = (int) std::floor (n.start / bpb + 1.0e-9);
        return b >= 0 && b < bars && inv[(size_t) b] >= 0;
    }), c.notes.end());
    c.notes.insert (c.notes.end(), fresh.begin(), fresh.end());
    c.clampToLength();
    return inv;
}
} // namespace arp::Transforms
