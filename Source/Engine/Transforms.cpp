#include "Transforms.h"
#include "Orchestrator.h"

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
    for (auto& part : c.parts) Orchestrator::transpose (part, delta, key, &c.scale());
}

Clip chain (const std::vector<Clip>& clips, const std::vector<int>& repeats)
{
    Clip out;
    if (clips.empty()) return out;
    out = clips.front();
    out.notes.clear();
    out.bass.clear();
    for (auto& part : out.parts) { part.notes.clear(); part.ctrls.clear(); }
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
            // orchestral parts travel with their pattern (notes pushed before a later pattern's
            // downbeat land at the end of the one before)
            for (size_t s = 0; s < out.parts.size(); ++s)
            {
                auto& dst = out.parts[s];
                for (auto n : c.parts[s].notes) { n.start += t; if (n.start >= 0.0 || t == 0.0) dst.notes.push_back (n); }
                for (auto x : c.parts[s].ctrls) { x.beat += t; dst.ctrls.push_back (x); }
                if (! c.parts[s].empty()) dst.style = c.parts[s].style;
            }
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
    for (auto& part : c.parts) Orchestrator::transpose (part, delta);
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
} // namespace arp::Transforms
