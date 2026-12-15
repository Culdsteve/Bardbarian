// Bardbarian Web: the Bardbarian engine (sagas, the arp / motif / theme / groove / phrase generators, battle
// drums, the hybrid orchestral synth and its presets, FX, MIDI and MP3 export) compiled to WebAssembly.
// It runs in a Web Worker (www/worker.js); the page talks to it with small JSON messages. It works like
// Arpventcha Web: the same page, plus a counter melody and Song mode written here on top of the engine.
#include <emscripten/bind.h>
#include <emscripten/val.h>
#include "Engine/Generator.h"
#include "Engine/ExtraModes.h"
#include "Engine/Transforms.h"
#include "Engine/SynthPresets.h"
#include "Engine/OfflineRenderer.h"
#include "Engine/NameGenerator.h"
#include "Engine/Composer.h"

using namespace arp;

namespace
{
// ============================================================================ parts and Song mode
constexpr int songMode = 5;                      // the page's sixth mode, after the engine's five
enum Part { partMelody = 1, partBass = 2, partCounter = 4, partDrums = 8, partAll = 15 };

/** One idea: the engine's clip plus what this layer adds (counter melody, song arrangement, per-bar chords). */
struct Idea
{
    Clip clip;
    std::vector<Note> counter;
    std::vector<int> arrangement;   // Part bits per bar; empty = everything everywhere
    std::vector<int> barDegrees;    // chord degree per bar (songs: the bridge moves); empty = from the progression
    int form = -1;                  // song form, -1 = not a song
    bool edited = false;            // a song whose melody was changed after it was made
};

struct State
{
    Idea idea;
    int mode = 1;                    // 0..4 engine modes, 5 = Song
    int style = 2, section = Generator::SectionVerse, saga = 0;
    float density = 0.6f, range = 0.4f, rest = 0.0f, loopEnd = 0.25f;
    int lengthBars = 4;
    juce::int64 seed = 1;
    bool melodyOn = true, bassOn = true, counterOn = true, drumsOn = true, fxOn = true, loop = true;
    juce::String preset { "Thunder Horns" }, bassPreset { "Same as melody" }, counterPreset { "Low Strings Ostinato" };
    std::vector<Idea> history;
    int historyIndex = -1;
    juce::Random rng;
    std::vector<float> audio;   // the last render, interleaved stereo
    double sampleRate = 44100.0;
};

State& st()
{
    static State s;
    return s;
}

bool isSong() { return st().mode == songMode; }
GenMode engineMode (int m) { return (GenMode) juce::jlimit (0, numGenModes - 1, m); }

juce::StringArray formNames()
{
    return { "War Saga", "March to Battle", "Short Skirmish", "Funeral Rite", "Hero's Return", "The Siege" };
}

std::vector<int> formSections (int form)
{
    using namespace Generator;
    switch (form)
    {
        case 0:  return { SectionIntro, SectionVerse, SectionPreChorus, SectionChorus, SectionVerse, SectionChorus, SectionBridge, SectionBuildUp, SectionClimax, SectionEnding };
        case 1:  return { SectionIntro, SectionVerse, SectionChorus, SectionVerse, SectionChorus, SectionClimax, SectionEnding };
        case 2:  return { SectionIntro, SectionChorus, SectionVerse, SectionClimax, SectionEnding };
        case 3:  return { SectionIntro, SectionVerse, SectionBridge, SectionVerse, SectionBreakdown, SectionEnding };
        case 4:  return { SectionIntro, SectionVerse, SectionPreChorus, SectionChorus, SectionBridge, SectionChorus, SectionClimax, SectionEnding };
        default: return { SectionIntro, SectionBuildUp, SectionChorus, SectionBreakdown, SectionBuildUp, SectionClimax, SectionEnding };
    }
}

/** Which parts play in a song section (before the on / off switches). */
int sectionParts (int section)
{
    using namespace Generator;
    switch (section)
    {
        case SectionIntro:     return partMelody | partDrums;
        case SectionVerse:     return partMelody | partBass | partDrums;
        case SectionPreChorus: return partMelody | partBass | partCounter | partDrums;
        case SectionBridge:    return partMelody | partBass | partCounter;
        case SectionBreakdown: return partMelody | partBass;
        case SectionBuildUp:   return partMelody | partBass | partDrums;
        default:               return partAll;   // Chorus, Climax, Ending
    }
}

// ============================================================================ counter melody
/** A counter melody that answers the clip's melody: it moves where the melody holds or rests, chord tones on
    strong beats, mostly contrary motion, under the melody, never on its pitch class on a strong beat. */
std::vector<Note> makeCounter (const Clip& c, juce::int64 seed)
{
    std::vector<Note> out;
    if (c.lengthBeats <= 0) return out;
    const auto& sc = c.scale();
    const double bpb = c.beatsPerBar();
    const double pulse = (c.sig.den == 8 && c.sig.num % 3 == 0) ? 1.5 : (c.sig.den == 8 ? 1.0 : 4.0 / juce::jmax (1, c.sig.den));
    juce::Random r ((seed & 0x7fffffff) * 4813 + 1777);

    auto melodyAt = [&c] (double t)
    {
        int p = -1;
        for (auto& n : c.notes)
            if (n.start <= t + 1.0e-6 && n.start + juce::jmax (n.length, 0.05) > t + 1.0e-6) p = juce::jmax (p, n.pitch);
        return p;
    };
    auto onsetAt = [&c] (double t)
    {
        for (auto& n : c.notes) if (std::abs (n.start - t) < 0.06) return true;
        return false;
    };
    auto inScale = [&c, &sc] (int p) { return Theory::snapToScale (p, c.key, sc) == p; };

    double melSum = 0; float velSum = 0;
    for (auto& n : c.notes) { melSum += n.pitch; velSum += n.velocity; }
    const int nMel = (int) c.notes.size();
    const int avgMel = nMel > 0 ? (int) std::round (melSum / nMel) : c.rootMidi() + 7;
    const float vel = juce::jlimit (0.3f, 0.85f, (nMel > 0 ? velSum / (float) nMel : 0.65f) * 0.8f);
    const int centre = juce::jlimit (c.rootMidi() - 10, c.rootMidi() + 9, avgMel - 10);
    const int lo = centre - 8, hi = centre + 8;
    int prev = centre;

    for (int bar = 0; bar < c.numBars(); ++bar)
    {
        const double b0 = bar * bpb, b1 = juce::jmin (c.lengthBeats, b0 + bpb);
        if (b1 <= b0 + 1.0e-9) break;
        const int deg = c.degreeAtBeat (b0 + 1.0e-3);
        std::array<int, 3> chordPc {};
        for (int k = 0; k < 3; ++k) chordPc[(size_t) k] = ((Theory::degreeToPitch (c.rootMidi(), sc, deg + 2 * k) % 12) + 12) % 12;
        auto isChordTone = [&chordPc] (int p) { const int pc = ((p % 12) + 12) % 12; return pc == chordPc[0] || pc == chordPc[1] || pc == chordPc[2]; };

        bool melodyInBar = false;
        for (auto& n : c.notes) if (n.start >= b0 - 1.0e-9 && n.start < b1 - 1.0e-9) { melodyInBar = true; break; }

        std::vector<double> onsets;
        if (! melodyInBar)
        {
            double t = b0;
            while (t < b1 - 1.0e-6)
            {
                const double left = b1 - t;
                const float x = r.nextFloat();
                double d = x < 0.45f ? 2.0 * pulse : x < 0.8f ? pulse : 3.0 * pulse;
                if (d > left + 1.0e-6) d = left;
                onsets.push_back (t);
                t += d;
            }
        }
        else
        {
            const bool skipDownbeat = onsetAt (b0) && r.nextFloat() < 0.35f;
            for (double t = b0; t < b1 - 1.0e-6; t += pulse)
            {
                if (t == b0 && ! skipDownbeat) { onsets.push_back (t); continue; }
                if (r.nextFloat() < (onsetAt (t) ? 0.3f : 0.8f)) onsets.push_back (t);
            }
            if (onsets.empty()) onsets.push_back (b0 + pulse < b1 - 1.0e-6 ? b0 + pulse : b0);
        }

        for (size_t i = 0; i < onsets.size(); ++i)
        {
            const double t = onsets[i];
            const double next = i + 1 < onsets.size() ? onsets[i + 1] : b1;
            const bool strong = std::abs (t - b0) < 1.0e-6 || (bpb >= 4.0 && std::abs (t - (b0 + bpb * 0.5)) < 1.0e-6);
            const int mNow = melodyAt (t), mBefore = melodyAt (juce::jmax (0.0, t - pulse));
            const int melDir = (mNow >= 0 && mBefore >= 0) ? (mNow > mBefore ? 1 : mNow < mBefore ? -1 : 0) : 0;
            const int want = melDir != 0 ? -melDir : (prev > centre ? -1 : 1);
            int best = prev;
            float bestScore = 1.0e9f;
            for (int p = lo; p <= hi; ++p)
            {
                if (! inScale (p)) continue;
                if (strong && ! isChordTone (p)) continue;
                float score = (float) std::abs (p - prev);
                if (std::abs (p - prev) > 7) score += 4.0f;
                if ((p - prev) * want < 0) score += 3.0f;
                if (p == prev) score += 1.5f;
                if (mNow >= 0)
                {
                    if (strong && (p % 12) == (mNow % 12)) score += 6.0f;
                    if (p > mNow - 3) score += 5.0f;
                }
                score += r.nextFloat() * 1.2f;
                if (score < bestScore) { bestScore = score; best = p; }
            }
            Note n;
            n.start = t;
            n.length = juce::jmax (1.0 / 16.0, (next - t) * 0.95);
            n.pitch = juce::jlimit (0, 127, best);
            n.velocity = juce::jlimit (0.2f, 1.0f, vel + (strong ? 0.05f : -0.03f));
            out.push_back (n);
            prev = best;
        }
    }
    return out;
}

// ============================================================================ generating
GenParams genParams (int section, juce::int64 seed)
{
    auto& s = st();
    GenParams g;
    g.mode = isSong() ? GenMode::Theme : engineMode (s.mode);
    g.style = s.style;
    g.section = section;
    g.density = s.density;
    g.range = s.range;
    g.lengthBars = s.lengthBars;
    g.seed = seed;
    return g;
}

/** The engine's figure for one section, with rests, loop end, bass and drums (like the plugin's postProcess). */
Clip generateSection (const Clip& ctx, int section, juce::int64 seed, int bars)
{
    auto& s = st();
    Clip in = ctx;
    in.section = section;
    auto p = genParams (section, seed);
    if (bars > 0) p.lengthBars = bars;
    Clip c = Generator::generate (in, p);
    Generator::applyRests (c, s.rest, seed);
    if (c.section != Generator::SectionEnding && ! isSong())
        Generator::applyLoopEnd (c, s.loopEnd * c.beatsPerBar());
    c.bass.clear();
    c.drums.clear();
    if (s.bassOn) c.bass = Generator::makeBass (c);
    if (s.drumsOn) c.drums = Generator::makeDrums (c, seed);
    return c;
}

void refreshParts (Idea& idea)
{
    auto& s = st();
    auto& c = idea.clip;
    c.bass.clear();
    c.drums.clear();
    idea.counter.clear();
    if (s.bassOn) c.bass = Generator::makeBass (c);
    if (s.drumsOn) c.drums = Generator::makeDrums (c, s.seed);
    if (s.counterOn) idea.counter = makeCounter (c, s.seed);
}

/** Song mode: a form of sections (Intro, Verse, Chorus ...) built from the engine's figures. The chorus
    is the same theme every time, the verse a second one, the bridge a third; the other sections restate
    the chorus theme shaped for their place in the song. The parts take turns through the sections. */
Idea makeSong (const Clip& context)
{
    auto& s = st();
    Idea song;
    song.form = (int) (s.seed % (juce::int64) formNames().size());
    const auto base = Generator::baseProgression (context.progression, context.section);
    const int bars = juce::jmax (4, (int) base.size());
    const int partsOn = partMelody | (s.bassOn ? partBass : 0) | (s.counterOn ? partCounter : 0) | (s.drumsOn ? partDrums : 0);
    Clip out = context;
    out.notes.clear(); out.bass.clear(); out.drums.clear();
    out.section = Generator::SectionVerse;
    out.progression = base;
    double at = 0.0;
    for (int sec : formSections (song.form))
    {
        using namespace Generator;
        const juce::int64 seed = sec == SectionVerse ? s.seed + 101 : sec == SectionBridge ? s.seed + 202 : s.seed;
        Clip ctx = context;
        ctx.progression = sectionProgression (base, sec);
        Clip c = generateSection (ctx, sec, seed, bars);
        const auto counter = s.counterOn ? makeCounter (c, seed) : std::vector<Note> {};
        const int parts = sectionParts (sec) & partsOn;
        auto add = [at] (std::vector<Note>& dst, const std::vector<Note>& src)
        {
            for (auto n : src) { n.start += at; dst.push_back (n); }
        };
        if (parts & partMelody)  add (out.notes, c.notes);
        if (parts & partBass)    add (out.bass, c.bass);
        if (parts & partDrums)   add (out.drums, c.drums);
        if (parts & partCounter) add (song.counter, counter);
        for (int b = 0; b < c.numBars(); ++b)
        {
            song.arrangement.push_back (parts);
            song.barDegrees.push_back (c.degreeAtBeat (b * c.beatsPerBar() + 1.0e-3));
        }
        at += c.lengthBeats;
    }
    out.lengthBeats = at;
    out.name = context.name;
    juce::Random nr (s.seed);
    out.name = NameGenerator::generate (out, nr);
    song.clip = out;
    return song;
}

Idea generated (const Clip& ctx)
{
    auto& s = st();
    if (isSong()) return makeSong (ctx);
    Idea idea;
    idea.clip = generateSection (ctx, s.section, s.seed, 0);
    if (s.counterOn) idea.counter = makeCounter (idea.clip, s.seed);
    return idea;
}

void commit (Idea idea)
{
    auto& s = st();
    idea.clip.sortNotes();
    s.idea = idea;
    if (s.historyIndex + 1 < (int) s.history.size()) s.history.resize ((size_t) s.historyIndex + 1);
    s.history.push_back (idea);
    if (s.history.size() > 100) s.history.erase (s.history.begin());
    s.historyIndex = (int) s.history.size() - 1;
}

void applyMoodContext (Clip& c, int mood)
{
    const auto m = ExtraModes::moodContext (mood, st().rng);
    c.scaleIndex = m.scaleIndex;
    c.bpm = m.bpm;
    if (m.progression.isNotEmpty()) c.progression = Theory::parseProgression (m.progression);
}

bool usesMoods() { auto& s = st(); return s.mode == (int) GenMode::Theme || s.mode == songMode; }

juce::StringArray stylesFor (int mode)
{
    return mode == songMode ? ExtraModes::moodNames() : Generator::stylesFor (engineMode (mode));
}

juce::StringArray modeNames()
{
    auto m = Generator::modeNames();
    m.add ("Song");
    return m;
}

// ============================================================================ sound
SynthParams presetParams (const juce::String& name)
{
    SynthParams sp = defaultsOf (SynthParams::descriptors());
    for (auto& p : SynthPresets::factory())
        if (p.name == name) { applyValues (sp, SynthParams::descriptors(), p.values); break; }
    return sp;
}

/** The melodic presets (what the dice may pick): not the drum and timpani sounds. */
juce::StringArray melodicPresets()
{
    juce::StringArray out;
    for (auto& p : SynthPresets::factory())
        if (p.category != "Percussion" && p.category != "Low End") out.add (p.name);
    return out;
}

Clip partClip (const Clip& baked, const std::vector<Note>& notes)
{
    Clip c = baked;
    c.notes = notes;
    c.bass.clear();
    c.drums.clear();
    return c;
}

/** Renders already-baked parts: each through its sound, the drums through the battle-drum kit, then FX and mixer. */
juce::AudioBuffer<float> mixParts (const Clip& baked, const std::vector<Note>& counter, double tail)
{
    auto& s = st();
    const double sr = s.sampleRate;
    std::vector<juce::AudioBuffer<float>> parts;
    std::vector<float> gains;
    const auto melodySp = presetParams (s.preset);
    const bool others = ! baked.bass.empty() || ! counter.empty() || ! baked.drums.empty();
    if (! baked.notes.empty() && (s.melodyOn || ! others))
    {
        parts.push_back (OfflineRenderer::renderDry (partClip (baked, baked.notes), melodySp, sr, tail));
        gains.push_back (0.0f);
    }
    if (! baked.bass.empty())
    {
        parts.push_back (OfflineRenderer::renderDry (partClip (baked, baked.bass),
                                                     s.bassPreset == "Same as melody" ? melodySp : presetParams (s.bassPreset), sr, tail));
        gains.push_back (-2.0f);
    }
    if (! counter.empty())
    {
        parts.push_back (OfflineRenderer::renderDry (partClip (baked, counter), presetParams (s.counterPreset), sr, tail));
        gains.push_back (-4.0f);
    }
    if (! baked.drums.empty())
    {
        Clip d = partClip (baked, {});
        d.drums = baked.drums;
        parts.push_back (OfflineRenderer::renderDry (d, melodySp, sr, tail));
        gains.push_back (-1.0f);
    }
    if (parts.empty()) parts.push_back (juce::AudioBuffer<float> (2, (int) (sr * 0.1)));
    int len = 0;
    for (auto& p : parts) len = juce::jmax (len, p.getNumSamples());
    for (auto& p : parts)
    {
        if (p.getNumSamples() < len) p.setSize (2, len, true, true);
        if (gains.size() < parts.size()) gains.push_back (0.0f);
    }
    for (auto& p : parts) if (p.getNumSamples() == (int) (sr * 0.1) && len == p.getNumSamples()) p.clear();
    return OfflineRenderer::mixAndMaster (parts, gains, defaultsOf (FxParams::descriptors()), baked.bpm, sr, s.fxOn);
}

/** Auto-level: half of the way to -1 dB peak from -13 dB, so each sound keeps some of its own level. */
float levelGain (float peak)
{
    if (peak <= 0.0f) return 1.0f;
    const float peakDb = juce::Decibels::gainToDecibels (peak);
    const float outDb = juce::jmin (-1.0f, -1.0f + 0.5f * (peakDb + 13.0f));
    return juce::jlimit (0.25f, 12.0f, juce::Decibels::decibelsToGain (outDb - peakDb));
}

struct Baked
{
    Clip clip;                  // melody, bass and drums at real tempo
    std::vector<Note> counter;
};

Baked bakeIdea (const Idea& idea)
{
    ArpPlayer::Settings ps;
    ps.transportPlaying = true;
    ps.loop = false;
    Baked b;
    b.clip = OfflineRenderer::bake (idea.clip, ps, 1);
    if (! idea.counter.empty())
        b.counter = OfflineRenderer::bake (partClip (idea.clip, idea.counter), ps, 1).notes;
    return b;
}

/** Playback renders the idea in segments of whole bars, so a long song starts playing after the first one. */
struct Segments
{
    Baked baked;
    std::vector<std::pair<double, double>> beats;
};
Segments& segments()
{
    static Segments s;
    return s;
}
constexpr double segmentTail = 3.5;

// ============================================================================ JSON
juce::var notesVar (const std::vector<Note>& v)
{
    juce::Array<juce::var> a;
    for (auto& n : v)
        a.add (juce::Array<juce::var> { n.pitch, n.start, n.length, n.velocity });
    return a;
}

int sigIndex (const TimeSig& t)
{
    for (int i = 0; i < (int) Theory::timeSigs().size(); ++i)
        if (Theory::timeSigs()[(size_t) i] == t) return i;
    return 2;
}

std::string clipJson()
{
    auto& s = st();
    const auto& idea = s.idea;
    const auto& c = idea.clip;
    auto* o = new juce::DynamicObject();
    o->setProperty ("name", c.name);
    o->setProperty ("key", c.key);
    o->setProperty ("scale", c.scaleIndex);
    o->setProperty ("bpm", c.bpm);
    o->setProperty ("sig", sigIndex (c.sig));
    o->setProperty ("beatsPerBar", c.beatsPerBar());
    o->setProperty ("firstBarBeats", Theory::firstBarBeats (c.sig));
    o->setProperty ("progression", Theory::progressionToText (Generator::baseProgression (c.progression, c.section), c.scale()));
    juce::Array<juce::var> chords;
    for (int b = 0; b < c.numBars(); ++b)
    {
        const int deg = b < (int) idea.barDegrees.size() ? idea.barDegrees[(size_t) b] : c.degreeAtBeat (b * c.beatsPerBar() + 1.0e-3);
        chords.add (Theory::diatonicChordName (c.key, c.scale(), deg));
    }
    o->setProperty ("chords", chords);
    o->setProperty ("lengthBeats", c.lengthBeats);
    o->setProperty ("notes", notesVar (c.notes));
    o->setProperty ("bass", notesVar (c.bass));
    o->setProperty ("counter", notesVar (idea.counter));
    o->setProperty ("drums", notesVar (c.drums));
    juce::Array<juce::var> arr;
    for (auto b : idea.arrangement) arr.add (b);
    o->setProperty ("arrangement", arr);
    o->setProperty ("mode", s.mode);
    o->setProperty ("style", s.style);
    o->setProperty ("section", s.section);
    o->setProperty ("saga", s.saga);
    o->setProperty ("form", idea.form >= 0 ? formNames()[idea.form] : juce::String());
    juce::String desc;
    if (s.mode == songMode) desc = ExtraModes::describe (GenMode::Theme, s.style);
    else desc = ExtraModes::describe (engineMode (s.mode), s.style);
    o->setProperty ("description", desc);
    o->setProperty ("sagaDescription", Generator::sagaDescription (s.saga));
    o->setProperty ("sectionDescription", Generator::sectionDescription (s.section));
    o->setProperty ("canUndo", s.historyIndex > 0);
    o->setProperty ("canRedo", s.historyIndex + 1 < (int) s.history.size());
    o->setProperty ("melodyOn", s.melodyOn);
    o->setProperty ("bassOn", s.bassOn);
    o->setProperty ("counterOn", s.counterOn);
    o->setProperty ("drumsOn", s.drumsOn);
    o->setProperty ("preset", s.preset);
    o->setProperty ("bassPreset", s.bassPreset);
    o->setProperty ("counterPreset", s.counterPreset);
    o->setProperty ("density", s.density);
    o->setProperty ("range", s.range);
    o->setProperty ("rest", s.rest);
    o->setProperty ("lengthBars", s.lengthBars);
    o->setProperty ("fxOn", s.fxOn);
    o->setProperty ("loop", s.loop);
    return juce::JSON::toString (juce::var (o), true).toStdString();
}

juce::String baseName()
{
    const auto& idea = st().idea;
    if (idea.form < 0) return ClipIO::safeFileName (ClipIO::exportBaseName (idea.clip));
    Clip c = idea.clip;   // a song: "Key Scale BPM Song - Name"
    c.section = -1;
    c.mode = GenMode::Arp;
    return ClipIO::safeFileName (ClipIO::exportBaseName (c).replace ("bpm - ", "bpm Song - "));
}

juce::String zipUp (const juce::Array<juce::File>& files, const juce::String& name)
{
    if (files.size() == 1) return files[0].getFileName();
    juce::ZipFile::Builder b;
    for (auto& f : files) b.addFile (f, 0, f.getFileName());
    auto z = juce::File ("/out").getChildFile (name + ".zip");
    juce::FileOutputStream os (z);
    if (! os.openedOk()) return {};
    b.writeToStream (os, nullptr);
    return z.getFileName();
}

std::string fresh (Clip ctx)
{
    commit (generated (ctx));
    return clipJson();
}

void newSeed() { auto& s = st(); s.seed = s.rng.nextInt64() & 0x7fffffff; }
} // namespace

// ============================================================================ API (all return JSON strings)
std::string lists()
{
    auto* o = new juce::DynamicObject();
    o->setProperty ("modes", modeNames());
    juce::Array<juce::var> styles;
    for (int m = 0; m <= songMode; ++m) styles.add (stylesFor (m));
    o->setProperty ("styles", styles);
    o->setProperty ("sections", Generator::sectionNames());
    o->setProperty ("sagas", Generator::sagaNames());
    o->setProperty ("keys", Theory::keyNames());
    juce::StringArray scales;
    for (auto& sc : Theory::scales()) scales.add (sc.name);
    o->setProperty ("scales", scales);
    juce::StringArray sigs;
    for (auto& t : Theory::timeSigs()) sigs.add (Theory::timeSigName (t));
    o->setProperty ("sigs", sigs);
    o->setProperty ("progressions", Theory::progressionPresets());
    juce::Array<juce::var> presets;
    for (auto& p : SynthPresets::factory())
        presets.add (juce::Array<juce::var> { p.name, p.category });
    o->setProperty ("presets", presets);
    return juce::JSON::toString (juce::var (o), true).toStdString();
}

std::string setSaga (int saga)
{
    auto& s = st();
    s.saga = juce::jlimit (0, Generator::sagaNames().size() - 1, saga);
    Clip c = s.idea.clip;
    c.section = s.section;
    Generator::applySaga (c, s.saga);
    const auto& d = Generator::sagaDefaults (s.saga);
    if (s.mode != songMode) { s.mode = (int) d.mode; s.style = d.style; }
    s.density = d.density;
    s.preset = d.preset;
    newSeed();
    return fresh (c);
}

std::string init (double sampleRate, int seed)
{
    auto& s = st();
    s.sampleRate = sampleRate;
    s.rng.setSeed (seed);
    s.seed = seed & 0x7fffffff;
    return setSaga (seed % Generator::sagaNames().size());
}

std::string generateNew (bool seedToo)
{
    if (seedToo) newSeed();
    return fresh (st().idea.clip);
}

std::string setMode (int mode)
{
    auto& s = st();
    const int m = juce::jlimit (0, songMode, mode);
    if (m != s.mode && (m == songMode || m == (int) GenMode::Theme)) { s.bassOn = s.counterOn = s.drumsOn = true; }
    s.mode = m;
    s.style = 0;
    Clip ctx = s.idea.clip;
    if (usesMoods()) applyMoodContext (ctx, 0);
    newSeed();
    return fresh (ctx);
}

std::string setStyle (int style)
{
    auto& s = st();
    s.style = juce::jlimit (0, stylesFor (s.mode).size() - 1, style);
    Clip ctx = s.idea.clip;
    if (usesMoods()) applyMoodContext (ctx, s.style);
    newSeed();
    return fresh (ctx);
}

std::string setSection (int section)
{
    auto& s = st();
    const auto base = Generator::baseProgression (s.idea.clip.progression, s.idea.clip.section);
    s.section = juce::jlimit (0, Generator::sectionNames().size() - 1, section);
    Clip c = s.idea.clip;
    c.progression = Generator::sectionProgression (base, s.section);
    c.section = s.section;
    return fresh (c);
}

/** Knobs: the same seed, so the idea is reshaped rather than replaced. */
std::string setKnobs (float density, float range, float rest, int lengthBars)
{
    auto& s = st();
    s.density = density; s.range = range; s.rest = rest; s.lengthBars = juce::jlimit (1, 16, lengthBars);
    auto idea = generated (s.idea.clip);
    idea.clip.name = s.idea.clip.name;
    commit (idea);
    return clipJson();
}

std::string setContext (int key, int scale, double bpm, int sig, std::string progression)
{
    auto& s = st();
    Idea idea = s.idea;
    Clip& c = idea.clip;
    const bool keyChanged = key != c.key || scale != c.scaleIndex;
    const auto newSig = Theory::timeSigs()[(size_t) juce::jlimit (0, (int) Theory::timeSigs().size() - 1, sig)];
    const bool sigChanged = newSig != c.sig;
    auto prog = Theory::parseProgression (juce::String (progression));
    const auto oldBase = Generator::baseProgression (c.progression, c.section);
    const bool progChanged = ! prog.empty() && prog != oldBase;
    c.bpm = juce::jlimit (30.0, 300.0, bpm);
    c.sig = newSig;
    if (! prog.empty()) c.progression = Generator::sectionProgression (prog, c.section);
    if (sigChanged || progChanged || (keyChanged && isSong()))
    {
        if (keyChanged) { c.key = key; c.scaleIndex = scale; }
        auto g = generated (c);
        g.clip.name = c.name;
        commit (g);
        return clipJson();
    }
    if (keyChanged)
    {
        Transforms::conformTo (c, key, scale);
        refreshParts (idea);
    }
    commit (idea);
    return clipJson();
}

std::string dice()
{
    auto& s = st();
    auto& r = s.rng;
    Clip c = s.idea.clip;
    // the dice stay inside a saga's world: its metre and tempo (varied), modal minor keys
    s.saga = r.nextInt (Generator::sagaNames().size());
    c.saga = s.saga;
    const auto& d = Generator::sagaDefaults (s.saga);
    s.section = r.nextInt (Generator::sectionNames().size());
    c.section = s.section;
    c.key = r.nextFloat() < 0.4f ? d.key : r.nextInt (12);
    static const int modal[] = { 1, 1, 2, 3, 7 };
    c.scaleIndex = r.nextFloat() < 0.5f ? d.scaleIndex : modal[r.nextInt (5)];
    c.sig = d.sig;
    c.bpm = std::round (d.bpm * (0.9 + r.nextFloat() * 0.2));
    auto presets = Theory::progressionPresets();
    const auto base = Theory::parseProgression (r.nextFloat() < 0.5f ? juce::String (d.progression) : presets[r.nextInt (juce::jmin (12, presets.size()))]);
    c.progression = Generator::sectionProgression (base, c.section);
    s.mode = (int) Generator::randomMode (r);
    s.style = r.nextInt (stylesFor (s.mode).size());
    if (r.nextFloat() < 0.3f) { s.mode = (int) d.mode; s.style = d.style; }
    if (s.mode == (int) GenMode::Theme) applyMoodContext (c, s.style);
    s.density = 0.25f + r.nextFloat() * 0.65f;
    s.range = 0.1f + r.nextFloat() * 0.7f;
    s.rest = r.nextFloat() < 0.5f ? 0.0f : 0.05f + r.nextFloat() * 0.35f;
    static const int bars[] = { 2, 4, 4, 4, 8 };
    s.lengthBars = bars[r.nextInt (5)];
    newSeed();
    // new sounds for the melody and the counter melody (not the same one twice)
    const auto melodic = melodicPresets();
    if (melodic.size() > 1)
    {
        s.preset = r.nextFloat() < 0.35f ? juce::String (d.preset) : melodic[r.nextInt (melodic.size())];
        do s.counterPreset = melodic[r.nextInt (melodic.size())]; while (s.counterPreset == s.preset);
    }
    return fresh (c);
}

std::string variation()
{
    auto& s = st();
    Idea idea = s.idea;
    idea.clip = Generator::variation (s.idea.clip, s.rng);
    if (isSong()) { idea.clip.bass = s.idea.clip.bass; idea.clip.drums = s.idea.clip.drums; idea.edited = true; }
    else refreshParts (idea);
    commit (idea);
    return clipJson();
}

std::string setParts (bool bassOn, bool counterOn, bool drumsOn)
{
    auto& s = st();
    s.bassOn = bassOn; s.counterOn = counterOn; s.drumsOn = drumsOn;
    if (isSong()) return generateNew (false);   // the arrangement depends on the parts
    Idea idea = s.idea;
    refreshParts (idea);
    commit (idea);
    return clipJson();
}

std::string setMelody (bool on)
{
    st().melodyOn = on;
    return clipJson();
}

std::string setSound (std::string preset, std::string bassPreset, std::string counterPreset, bool fxOn, bool loop)
{
    auto& s = st();
    s.preset = preset; s.bassPreset = bassPreset; s.counterPreset = counterPreset;
    s.fxOn = fxOn; s.loop = loop;
    return clipJson();
}

std::string transform (std::string what)
{
    auto& s = st();
    Idea idea = s.idea;
    Clip& c = idea.clip;
    juce::Random& r = s.rng;
    if (what == "octUp" || what == "octDown") { Transforms::selectAll (c, false); Transforms::transposeOctave (c, what == "octUp" ? 1 : -1); }
    else if (what == "quantize") Transforms::quantize (c, c.grid);
    else if (what == "humanize") Transforms::humanize (c, r);
    else if (what == "scatter")  Transforms::scatterPitch (c, r);
    else if (what == "velocity") Transforms::randomizeVelocities (c, r);
    else if (what == "gates")    Transforms::randomizeGates (c, r);
    else return clipJson();
    if (isSong()) idea.edited = true;
    else refreshParts (idea);
    commit (idea);
    return clipJson();
}

std::string undo()
{
    auto& s = st();
    if (s.historyIndex > 0) s.idea = s.history[(size_t) --s.historyIndex];
    return clipJson();
}

std::string redo()
{
    auto& s = st();
    if (s.historyIndex + 1 < (int) s.history.size()) s.idea = s.history[(size_t) ++s.historyIndex];
    return clipJson();
}

std::string renameClip (std::string name)
{
    auto& s = st();
    Idea idea = s.idea;
    idea.clip.name = juce::String (name).trim();
    if (idea.clip.name.isEmpty()) idea.clip.name = NameGenerator::generate (idea.clip, s.rng);
    commit (idea);
    return clipJson();
}

/** Bakes the idea for playback and splits it into segments of whole bars (about 8 seconds each). */
std::string prepareSegments()
{
    auto& s = st();
    auto& seg = segments();
    seg.baked = bakeIdea (s.idea);
    seg.beats.clear();
    const auto& b = seg.baked.clip;
    const double secPerBeat = 60.0 / juce::jmax (1.0, b.bpm);
    const double bar = b.beatsPerBar(), total = juce::jmax (bar * 0.25, b.lengthBeats);
    const int barsPerSegment = juce::jlimit (1, 8, (int) std::floor (8.0 / (bar * secPerBeat)));
    for (double x = 0.0; x < total - 1.0e-6; x += bar * barsPerSegment)
        seg.beats.push_back ({ x, juce::jmin (total, x + bar * barsPerSegment) });
    auto* o = new juce::DynamicObject();
    o->setProperty ("clipSeconds", total * secPerBeat);
    o->setProperty ("tail", segmentTail);
    juce::Array<juce::var> list;
    for (auto& [a, z] : seg.beats) list.add (juce::Array<juce::var> { a * secPerBeat, z * secPerBeat });
    o->setProperty ("segments", list);
    return juce::JSON::toString (juce::var (o), true).toStdString();
}

std::string renderSegment (int i)
{
    auto& s = st();
    auto& seg = segments();
    s.audio.clear();
    int n = 0;
    if (i >= 0 && i < (int) seg.beats.size())
    {
        const auto [from, to] = seg.beats[(size_t) i];
        auto cut = [from = from, to = to] (const std::vector<Note>& v)
        {
            std::vector<Note> out;
            for (auto x : v)
                if (x.start >= from - 1.0e-6 && x.start < to - 1.0e-6) { x.start -= from; out.push_back (x); }
            return out;
        };
        Clip part = seg.baked.clip;
        part.notes = cut (part.notes); part.bass = cut (part.bass); part.drums = cut (part.drums);
        part.lengthBeats = to - from;
        const auto counter = cut (seg.baked.counter);
        if (! (part.notes.empty() && part.bass.empty() && part.drums.empty() && counter.empty()))
        {
            auto mix = mixParts (part, counter, segmentTail);
            n = mix.getNumSamples();
            s.audio.assign ((size_t) n * 2, 0.0f);
            for (int k = 0; k < n; ++k)
            {
                s.audio[(size_t) k * 2] = mix.getSample (0, k);
                s.audio[(size_t) k * 2 + 1] = mix.getSample (juce::jmin (1, mix.getNumChannels() - 1), k);
            }
        }
    }
    auto* o = new juce::DynamicObject();
    o->setProperty ("frames", n);
    o->setProperty ("sampleRate", s.sampleRate);
    return juce::JSON::toString (juce::var (o), true).toStdString();
}

emscripten::val audioData()
{
    auto& a = st().audio;
    return emscripten::val (emscripten::typed_memory_view (a.size(), a.data()));
}

/** Writes the export into /out and returns { file } (a .mid, .mp3, .wav or a .zip of several). */
std::string exportFiles (std::string kind)
{
    auto& s = st();
    juce::File dir ("/out");
    dir.deleteRecursively();
    dir.createDirectory();
    const auto base = baseName();
    juce::Array<juce::File> files;
    const auto baked = bakeIdea (s.idea);
    if (kind == "midi" || kind == "mp3midi")
    {
        const auto melodyFile = dir.getChildFile (base + ".mid");
        files.addArray (ClipIO::writeMidiWithBass (baked.clip, melodyFile));
        if (! baked.counter.empty())
        {
            auto f = dir.getChildFile (base + " Counter.mid");
            if (ClipIO::writeMidi (partClip (baked.clip, baked.counter), f, 3)) files.add (f);
        }
        // every part in one file: melody ch 1, bass ch 2, counter ch 3, drums ch 10
        juce::MidiFile all;
        auto addTrack = [&all] (const Clip& c, int channel)
        {
            if (c.notes.empty()) return;
            auto mf = c.toMidiFile (channel);
            all.setTicksPerQuarterNote (mf.getTimeFormat() > 0 ? mf.getTimeFormat() : 960);
            for (int t = 0; t < mf.getNumTracks(); ++t) all.addTrack (*mf.getTrack (t));
        };
        addTrack (partClip (baked.clip, baked.clip.notes), 1);
        addTrack (partClip (baked.clip, baked.clip.bass), 2);
        addTrack (partClip (baked.clip, baked.counter), 3);
        addTrack (partClip (baked.clip, baked.clip.drums), 10);
        if (all.getNumTracks() > 1)
        {
            auto f = dir.getChildFile (base + " All Parts.mid");
            juce::FileOutputStream os (f);
            if (os.openedOk() && all.writeTo (os)) files.add (f);
        }
    }
    if (kind == "mp3" || kind == "wav" || kind == "mp3midi")
    {
        auto mix = mixParts (baked.clip, baked.counter, 5.0);
        mix.applyGain (levelGain (mix.getMagnitude (0, mix.getNumSamples())));
        auto f = dir.getChildFile (base + (kind == "wav" ? ".wav" : ".mp3"));
        if (OfflineRenderer::writeAudioFile (mix, s.sampleRate, f)) files.insert (0, f);
    }
    auto* o = new juce::DynamicObject();
    o->setProperty ("file", files.isEmpty() ? juce::String() : "/out/" + zipUp (files, base));
    return juce::JSON::toString (juce::var (o), true).toStdString();
}

/** The idea as XML, kept small enough for a link in a text message: the bass, drums and counter melody
    are left out (the engine makes the same ones again from the melody and the seed), and so is the melody
    of a song nobody has edited (the whole song is made again from its context and seed). */
std::string saveState()
{
    auto& s = st();
    Clip c = s.idea.clip;
    c.bass.clear();
    c.drums.clear();
    const bool song = s.idea.form >= 0;
    if (song && ! s.idea.edited) c.notes.clear();
    auto v = c.toValueTree();
    v.setProperty ("web_form", s.idea.form, nullptr);
    v.setProperty ("web_edited", s.idea.edited, nullptr);
    v.setProperty ("web_mode", s.mode, nullptr);
    v.setProperty ("web_style", s.style, nullptr);
    v.setProperty ("web_section", s.section, nullptr);
    v.setProperty ("web_saga", s.saga, nullptr);
    v.setProperty ("web_seed", (juce::int64) s.seed, nullptr);
    v.setProperty ("web_density", s.density, nullptr);
    v.setProperty ("web_range", s.range, nullptr);
    v.setProperty ("web_rest", s.rest, nullptr);
    v.setProperty ("web_length", s.lengthBars, nullptr);
    v.setProperty ("web_melody", s.melodyOn, nullptr);
    v.setProperty ("web_bass", s.bassOn, nullptr);
    v.setProperty ("web_counter", s.counterOn, nullptr);
    v.setProperty ("web_drums", s.drumsOn, nullptr);
    v.setProperty ("web_preset", s.preset, nullptr);
    v.setProperty ("web_bassPreset", s.bassPreset, nullptr);
    v.setProperty ("web_counterPreset", s.counterPreset, nullptr);
    v.setProperty ("web_fx", s.fxOn, nullptr);
    v.setProperty ("web_loop", s.loop, nullptr);
    return v.toXmlString().toStdString();
}

std::string loadState (std::string xml)
{
    auto& s = st();
    auto v = juce::ValueTree::fromXml (juce::String (xml));
    if (! v.isValid()) return clipJson();
    s.mode = juce::jlimit (0, songMode, (int) v.getProperty ("web_mode", s.mode));
    s.style = v.getProperty ("web_style", s.style);
    s.section = v.getProperty ("web_section", s.section);
    s.saga = v.getProperty ("web_saga", s.saga);
    s.seed = (juce::int64) v.getProperty ("web_seed", (juce::int64) s.seed);
    s.density = v.getProperty ("web_density", s.density);
    s.range = v.getProperty ("web_range", s.range);
    s.rest = v.getProperty ("web_rest", s.rest);
    s.lengthBars = v.getProperty ("web_length", s.lengthBars);
    s.melodyOn = v.getProperty ("web_melody", true);
    s.bassOn = v.getProperty ("web_bass", s.bassOn);
    s.counterOn = v.getProperty ("web_counter", s.counterOn);
    s.drumsOn = v.getProperty ("web_drums", s.drumsOn);
    s.preset = v.getProperty ("web_preset", s.preset).toString();
    s.bassPreset = v.getProperty ("web_bassPreset", s.bassPreset).toString();
    s.counterPreset = v.getProperty ("web_counterPreset", s.counterPreset).toString();
    s.fxOn = v.getProperty ("web_fx", s.fxOn);
    s.loop = v.getProperty ("web_loop", s.loop);
    const Clip saved = Clip::fromValueTree (v);
    const int form = v.getProperty ("web_form", -1);
    Idea idea;
    if (form >= 0)
    {
        const int mode = s.mode;
        s.mode = songMode;
        idea = makeSong (saved);
        s.mode = mode;
        idea.edited = v.getProperty ("web_edited", false);
        if (idea.edited) idea.clip.notes = saved.notes;
        idea.clip.name = saved.name;
    }
    else
    {
        idea.clip = saved;
        refreshParts (idea);
    }
    commit (idea);
    return clipJson();
}

EMSCRIPTEN_BINDINGS (bardbarian)
{
    emscripten::function ("lists", &lists);
    emscripten::function ("init", &init);
    emscripten::function ("setSaga", &setSaga);
    emscripten::function ("generateNew", &generateNew);
    emscripten::function ("setMode", &setMode);
    emscripten::function ("setStyle", &setStyle);
    emscripten::function ("setSection", &setSection);
    emscripten::function ("setKnobs", &setKnobs);
    emscripten::function ("setContext", &setContext);
    emscripten::function ("dice", &dice);
    emscripten::function ("variation", &variation);
    emscripten::function ("setParts", &setParts);
    emscripten::function ("setMelody", &setMelody);
    emscripten::function ("setSound", &setSound);
    emscripten::function ("transform", &transform);
    emscripten::function ("undo", &undo);
    emscripten::function ("redo", &redo);
    emscripten::function ("rename", &renameClip);
    emscripten::function ("prepareSegments", &prepareSegments);
    emscripten::function ("renderSegment", &renderSegment);
    emscripten::function ("audioData", &audioData);
    emscripten::function ("exportFiles", &exportFiles);
    emscripten::function ("saveState", &saveState);
    emscripten::function ("loadState", &loadState);
}
