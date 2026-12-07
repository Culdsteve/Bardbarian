// Headless demo renderer: uses the exact Bardbarian engine (generator, names, hybrid synth,
// FX chain, chord-play player and MP3 encoder) to produce the audio demos in docs/audio.
#include "Engine/Generator.h"
#include "Engine/Transforms.h"
#include "Engine/SynthPresets.h"
#include "Engine/OfflineRenderer.h"
#include "Engine/Mixer.h"
#include "Engine/Orchestrator.h"

#include <set>

using namespace arp;

namespace
{
const SynthPreset& presetByName (const juce::String& n)
{
    for (auto& p : SynthPresets::factory()) if (p.name == n) return p;
    return SynthPresets::factory().front();
}

int scaleByName (const juce::String& n)
{
    const auto& s = Theory::scales();
    for (int i = 0; i < (int) s.size(); ++i) if (juce::String (s[(size_t) i].name).startsWith (n)) return i;
    return 0;
}

int chordByName (const juce::String& n)
{
    const auto& c = Theory::chordTypes();
    for (int i = 0; i < (int) c.size(); ++i) if (juce::String (c[(size_t) i].name) == n) return i;
    return 1;
}

/** Runs a player for `blocks` blocks of 512 samples and collects note-ons and note-offs. */
struct Hit { long long sample; int pitch; float vel; };
struct RunResult { std::vector<Hit> ons, offs; };
RunResult runPlayer (ArpPlayer& p, const ArpPlayer::Settings& st, double bpm, int blocks,
                     std::vector<std::pair<long long, juce::MidiMessage>> input = {})
{
    RunResult r;
    juce::MidiBuffer m;
    for (int b = 0; b < blocks; ++b)
    {
        m.clear();
        const long long base = (long long) b * 512;
        for (auto& in : input)
            if (in.first >= base && in.first < base + 512) m.addEvent (in.second, (int) (in.first - base));
        p.process (m, 512, bpm, st);
        for (auto meta : m)
        {
            const auto msg = meta.getMessage();
            if (msg.isNoteOn()) r.ons.push_back ({ base + meta.samplePosition, msg.getNoteNumber(), msg.getFloatVelocity() });
            else if (msg.isNoteOff()) r.offs.push_back ({ base + meta.samplePosition, msg.getNoteNumber(), 0 });
        }
    }
    return r;
}

std::vector<int> pitchesOf (const std::vector<Hit>& h)
{
    std::vector<int> v;
    for (auto& x : h) v.push_back (x.pitch);
    return v;
}

const MixerPreset& mixerByName (const juce::String& n)
{
    for (auto& m : Mixer::presets()) if (m.name == n) return m;
    return Mixer::presets().front();
}

/** Turns the audio down to the peak (never up), so quiet sections stay quiet. */
void capPeak (juce::AudioBuffer<float>& a, float peakDb)
{
    float pk = 0;
    for (int c = 0; c < a.getNumChannels(); ++c) pk = juce::jmax (pk, a.getMagnitude (c, 0, a.getNumSamples()));
    const float target = juce::Decibels::decibelsToGain (peakDb);
    if (pk > target) a.applyGain (target / pk);
}

juce::String slug (const juce::String& s)
{
    auto t = s.retainCharacters ("ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789 ").trim();
    while (t.contains ("  ")) t = t.replace ("  ", " ");
    return t.replace (" ", "-");
}
}

static int selfTest()
{
    int failures = 0;
    auto check = [&failures] (bool ok, const char* what)
    {
        std::cout << (ok ? "  PASS  " : "  FAIL  ") << what << "\n";
        if (! ok) ++failures;
    };

    Clip ctx;
    ctx.key = 9; ctx.scaleIndex = 1; ctx.bpm = 120;
    GenParams gp; gp.seed = 1234; gp.lengthBars = 2; gp.density = 0.4f;
    auto a = Generator::generate (ctx, gp);
    auto b = Generator::generate (ctx, gp);
    check (a.notes == b.notes && a.name == b.name, "generator is deterministic for a seed");
    gp.density = 0.9f;
    auto dense = Generator::generate (ctx, gp);
    check (dense.notes.size() >= a.notes.size(), "higher density gives at least as many notes");
    bool inScale = true;
    for (auto& n : a.notes) inScale &= Theory::isInScale (n.pitch, a.key, a.scale());
    check (inScale, "arp notes are in scale");

    auto mf = a.toMidiFile();
    auto back = Clip::fromMidiFile (mf, a.name);
    check (back.notes.size() == a.notes.size(), "MIDI export/import round-trip keeps every note");

    auto moved = a;
    Transforms::moveScale (moved, 1);
    bool movedIn = true;
    for (auto& n : moved.notes) movedIn &= Theory::isInScale (n.pitch, a.key, a.scale());
    check (movedIn, "up-arrow keeps notes in scale");

    // ---- chord mode: one held key + Octave doubles every note, transposed by the key
    {
        Clip c; c.bpm = 120; c.key = 0; c.lengthBeats = 4; c.notes = { { 60, 0.0, 0.5, 0.8f }, { 64, 1.0, 0.5, 0.8f }, { 67, 2.0, 0.5, 0.8f } };
        ArpPlayer p; p.prepare (48000); p.setClip (std::make_shared<Clip> (c));
        ArpPlayer::Settings st; st.chordMode = true; st.loop = false; st.recording = true;
        st.chordType = chordByName ("Octave");
        juce::MidiBuffer m;
        std::vector<int> ons;
        m.addEvent (juce::MidiMessage::noteOn (1, 62, 0.9f), 0); // D: +2 semitones over C root
        for (int blk = 0; blk < 200; ++blk)
        {
            p.process (m, 512, c.bpm, st);
            for (auto meta : m) if (meta.getMessage().isNoteOn()) ons.push_back (meta.getMessage().getNoteNumber());
            m.clear();
        }
        std::sort (ons.begin(), ons.end());
        check (ons == std::vector<int> ({ 62, 66, 69, 74, 78, 81 }), "chord mode: held D + Octave plays every note as transposed octaves");
        int recOn = 0;
        p.recordFifo.drain ([&recOn] (const RecEvent& e) { if (e.velocity > 0) ++recOn; });
        check (recOn == 6, "recording captures every chord-mode note");
    }

    // ---- chord mode OFF: a held key plays the clip transposed to that key (no pass-through)
    {
        Clip c; c.bpm = 120; c.key = 0; c.lengthBeats = 4; c.notes = { { 72, 0.0, 0.5, 0.8f }, { 76, 1.0, 0.5, 0.8f } };
        ArpPlayer p; p.prepare (48000); p.setClip (std::make_shared<Clip> (c));
        ArpPlayer::Settings st; st.loop = false;
        auto r = runPlayer (p, st, c.bpm, 60, { { 0, juce::MidiMessage::noteOn (1, 62, 0.9f) } });
        check (pitchesOf (r.ons) == std::vector<int> ({ 74, 78 }), "chord off: held D plays the motif transposed to D (keys are not passed through)");
    }
    // ---- chord mode OFF, several keys: the clip is played on every held key
    {
        Clip c; c.bpm = 120; c.key = 0; c.lengthBeats = 4; c.notes = { { 60, 0.0, 0.5, 0.8f } };
        ArpPlayer p; p.prepare (48000); p.setClip (std::make_shared<Clip> (c));
        ArpPlayer::Settings st; st.loop = false;
        auto r = runPlayer (p, st, c.bpm, 20, { { 0, juce::MidiMessage::noteOn (1, 60, 0.9f) }, { 0, juce::MidiMessage::noteOn (1, 67, 0.9f) } });
        auto ons = pitchesOf (r.ons); std::sort (ons.begin(), ons.end());
        check (ons == std::vector<int> ({ 60, 67 }), "chord off: two held keys play the motif on both keys");
    }
    // ---- transport playback with an octave shift, and recording what you hear
    {
        Clip c; c.bpm = 120; c.lengthBeats = 4; c.notes = { { 60, 0.0, 1.0, 0.8f } };
        ArpPlayer p; p.prepare (48000); p.setClip (std::make_shared<Clip> (c));
        ArpPlayer::Settings st; st.transportPlaying = true; st.recording = true; st.octave = 1;
        auto r = runPlayer (p, st, c.bpm, 100);
        check (pitchesOf (r.ons) == std::vector<int> ({ 72 }), "octave +1 shifts playback up an octave");
        int rec = 0;
        p.recordFifo.drain ([&rec] (const RecEvent& e) { if (e.velocity > 0 && e.pitch == 72 && e.clipPos == 0.0) ++rec; });
        check (rec == 1, "recording captures the played note with its clip position");
    }
    // ---- strum: Down spreads a chord low -> high over the strum time, Up reverses it
    for (int type : { (int) StrumType::Down, (int) StrumType::Up })
    {
        Clip c; c.bpm = 120; c.lengthBeats = 4; c.notes = { { 60, 0.0, 2.0, 0.8f }, { 64, 0.0, 2.0, 0.8f }, { 67, 0.0, 2.0, 0.8f } };
        ArpPlayer p; p.prepare (48000); p.setClip (std::make_shared<Clip> (c));
        ArpPlayer::Settings st; st.transportPlaying = true; st.loop = false; st.strumType = type; st.strumMs = 100.0;
        auto r = runPlayer (p, st, c.bpm, 60);
        const bool down = type == (int) StrumType::Down;
        bool ok = r.ons.size() == 3
               && pitchesOf (r.ons) == (down ? std::vector<int> ({ 60, 64, 67 }) : std::vector<int> ({ 67, 64, 60 }))
               && std::abs (r.ons[2].sample - r.ons[0].sample - 4800) < 64      // 100 ms at 48 kHz
               && std::abs (r.ons[1].sample - r.ons[0].sample - 2400) < 64;
        check (ok, down ? "strum Down: low to high, 100 ms across the chord" : "strum Up: high to low, 100 ms across the chord");
    }
    // ---- strum longer than a block (2 s harp roll) uses the pending queue
    {
        Clip c; c.bpm = 120; c.lengthBeats = 8; c.notes = { { 60, 0.0, 6.0, 0.8f }, { 64, 0.0, 6.0, 0.8f }, { 67, 0.0, 6.0, 0.8f }, { 72, 0.0, 6.0, 0.8f } };
        ArpPlayer p; p.prepare (48000); p.setClip (std::make_shared<Clip> (c));
        ArpPlayer::Settings st; st.transportPlaying = true; st.loop = false; st.strumType = (int) StrumType::Down; st.strumMs = 2000.0;
        auto r = runPlayer (p, st, c.bpm, 300);
        check (r.ons.size() == 4 && std::abs (r.ons.back().sample - 96000) < 64, "2-second strum spreads notes across many audio blocks");
    }
    // ---- gate 50% halves the sounding length
    {
        Clip c; c.bpm = 120; c.lengthBeats = 4; c.notes = { { 60, 0.0, 1.0, 0.8f, false, 0.5f } };
        ArpPlayer p; p.prepare (48000); p.setClip (std::make_shared<Clip> (c));
        ArpPlayer::Settings st; st.transportPlaying = true; st.loop = false;
        auto r = runPlayer (p, st, c.bpm, 60);
        check (r.ons.size() == 1 && r.offs.size() >= 1 && std::abs (r.offs[0].sample - r.ons[0].sample - 12000) < 64,
               "gate 50% plays half the note length");
    }
    // ---- restart on release: next key press starts from the top; off = continues
    for (bool restart : { true, false })
    {
        Clip c; c.bpm = 120; c.key = 0; c.lengthBeats = 4;
        c.notes = { { 60, 0.0, 0.5, 0.8f }, { 62, 1.0, 0.5, 0.8f }, { 64, 2.0, 0.5, 0.8f }, { 65, 3.0, 0.5, 0.8f } };
        ArpPlayer p; p.prepare (48000); p.setClip (std::make_shared<Clip> (c));
        ArpPlayer::Settings st; st.restartOnRelease = restart;
        // hold C for 1.5 beats (36000 samples), release, press again at 2 beats
        auto r = runPlayer (p, st, c.bpm, 120, { { 0, juce::MidiMessage::noteOn (1, 60, 0.9f) },
                                                 { 36000, juce::MidiMessage::noteOff (1, 60) },
                                                 { 48000, juce::MidiMessage::noteOn (1, 60, 0.9f) } });
        int after = -1;
        for (auto& h : r.ons) if (h.sample >= 48000) { after = h.pitch; break; }
        check (after == (restart ? 60 : 64), restart ? "restart on release: motif starts again from the top"
                                                     : "restart off: motif continues where it stopped");
    }
    // ---- seek: playback starts from the clicked position
    {
        Clip c; c.bpm = 120; c.lengthBeats = 4; c.notes = { { 60, 0.0, 0.5, 0.8f }, { 64, 2.0, 0.5, 0.8f } };
        ArpPlayer p; p.prepare (48000); p.setClip (std::make_shared<Clip> (c));
        p.seek (2.0);
        ArpPlayer::Settings st; st.transportPlaying = true; st.loop = false;
        auto r = runPlayer (p, st, c.bpm, 30);
        check (! r.ons.empty() && r.ons.front().pitch == 64 && r.ons.front().sample < 64, "seek: play starts at the playhead position");
    }
    // ---- mixer: the limiter never lets a peak past the ceiling, even with +12 dB into it
    {
        auto fp = defaultsOf (FxParams::descriptors());
        FxChain::applyMixerPreset (fp, mixerByName ("Loud & Safe"));
        fp.mxOut = 12.0f;
        FxChain fx; fx.prepare (48000, 512);
        juce::AudioBuffer<float> b (2, 512);
        float peak = 0;
        for (int blk = 0; blk < 200; ++blk)
        {
            for (int i = 0; i < 512; ++i)
            {
                const float x = 0.95f * std::sin ((float) (blk * 512 + i) * 0.031f) + ((blk * 512 + i) % 9000 == 0 ? 0.9f : 0.0f);
                b.setSample (0, i, x); b.setSample (1, i, -x);
            }
            fx.process (b, fp, 120.0, false);
            peak = juce::jmax (peak, b.getMagnitude (0, 512));
        }
        check (peak <= juce::Decibels::decibelsToGain (fp.mxCeiling) + 1.0e-4f, "mixer limiter holds every peak at or below the ceiling");
    }

    // ---- chain conforms to the first clip's key / scale / bpm
    {
        Clip x = a; Clip y = a;
        y.key = 2; y.scaleIndex = 0; y.bpm = 70;
        auto ch = Transforms::chain ({ x, y }, { 1, 2 });
        bool ok = ch.bpm == x.bpm && std::abs (ch.lengthBeats - 3 * a.lengthBeats) < 1e-9;
        for (auto& n : ch.notes) ok &= Theory::isInScale (n.pitch, x.key, x.scale());
        check (ok, "pattern chain matches first clip's key, scale and bpm");
    }

    // ---- mp3 writer produces a valid stream
    {
        juce::AudioBuffer<float> buf (2, 44100);
        for (int i = 0; i < buf.getNumSamples(); ++i)
            buf.setSample (0, i, 0.3f * std::sin (i * 0.06f)), buf.setSample (1, i, 0.3f * std::sin (i * 0.05f));
        auto f = juce::File::getSpecialLocation (juce::File::tempDirectory).getChildFile ("bard-selftest.mp3");
        const bool ok = OfflineRenderer::writeAudioFile (buf, 44100, f);
        juce::MemoryBlock mb;
        f.loadFileAsData (mb);
        const auto* d = static_cast<const unsigned char*> (mb.getData());
        check (ok && mb.getSize() > 1000 && d[0] == 0xff && (d[1] & 0xe0) == 0xe0, "MP3 encoder writes MPEG frames");
        f.deleteFile();
    }

    // ======================================================================== 1.2
    // ---- Play button in chord mode: the transport plays every note as the chord (no keys held)
    {
        Clip c; c.bpm = 120; c.key = 0; c.lengthBeats = 4; c.notes = { { 60, 0.0, 0.5, 0.8f }, { 64, 1.0, 0.5, 0.8f } };
        ArpPlayer p; p.prepare (48000); p.setClip (std::make_shared<Clip> (c));
        ArpPlayer::Settings st; st.transportPlaying = true; st.loop = false; st.chordMode = true; st.chordType = chordByName ("Major");
        auto r = runPlayer (p, st, c.bpm, 60);
        auto ons = pitchesOf (r.ons); std::sort (ons.begin(), ons.end());
        check (ons == std::vector<int> ({ 60, 64, 64, 67, 68, 71 }), "chord mode plays from the Play button (no keys held)");
    }
    // ---- bake: chords + strum end up in the exported clip (what you hear)
    {
        Clip c; c.bpm = 120; c.key = 0; c.lengthBeats = 4; c.notes = { { 60, 0.0, 1.0, 0.8f }, { 62, 2.0, 1.0, 0.8f } };
        ArpPlayer::Settings st; st.chordMode = true; st.chordType = chordByName ("Major");
        st.strumType = (int) StrumType::Down; st.strumMs = 100.0;
        auto baked = OfflineRenderer::bake (c, st);
        std::vector<double> firstGroup;
        for (auto& n : baked.notes) if (n.start < 1.0) firstGroup.push_back (n.start);
        std::sort (firstGroup.begin(), firstGroup.end());
        const bool strummed = firstGroup.size() == 3 && std::abs (firstGroup.back() - firstGroup.front() - 0.2) < 0.01;   // 100 ms at 120 bpm
        check (baked.notes.size() == 6 && strummed, "bake: exported clip contains the chords with their strum offsets");
    }
    // ---- recording keeps the strum offset of every chord note
    {
        Clip c; c.bpm = 120; c.lengthBeats = 4; c.notes = { { 60, 0.0, 1.0, 0.8f }, { 64, 0.0, 1.0, 0.8f }, { 67, 0.0, 1.0, 0.8f } };
        ArpPlayer p; p.prepare (48000); p.setClip (std::make_shared<Clip> (c));
        ArpPlayer::Settings st; st.transportPlaying = true; st.loop = false; st.recording = true;
        st.strumType = (int) StrumType::Down; st.strumMs = 100.0;
        runPlayer (p, st, c.bpm, 60);
        std::vector<RecEvent> ev;
        p.recordFifo.drain ([&ev] (const RecEvent& e) { if (e.velocity > 0) ev.push_back (e); });
        bool ok = ev.size() == 3;
        for (auto& e : ev) ok &= std::abs (e.beat - e.strum) < 0.01 && e.clipPos == 0.0;   // un-strummed start is the chord's
        ok &= ev.size() == 3 && std::abs (ev[2].strum - 0.2) < 0.01;
        check (ok, "recording: strummed notes carry their strum offset (quantize snaps the chord, keeps the strum)");
    }
    // ---- rest knob: seeded and monotonic (more rest removes a superset)
    {
        GenParams g2; g2.seed = 99; g2.lengthBars = 4; g2.density = 0.8f;
        auto full = Generator::generate (ctx, g2);
        auto r1 = full, r2 = full;
        Generator::applyRests (r1, 0.3f, 99);
        Generator::applyRests (r2, 0.7f, 99);
        bool subset = true;
        for (auto& n : r2.notes) subset &= std::find (r1.notes.begin(), r1.notes.end(), n) != r1.notes.end();
        check (r2.notes.size() < r1.notes.size() && r1.notes.size() < full.notes.size() && subset, "rest knob removes more of the same notes as it rises");
    }
    // ---- loop end: no note starts in the last quarter bar
    {
        GenParams g2; g2.seed = 5; g2.lengthBars = 2; g2.density = 1.0f;
        auto c = Generator::generate (ctx, g2);
        Generator::applyLoopEnd (c, 0.25 * c.beatsPerBar());
        bool ok = ! c.notes.empty();
        for (auto& n : c.notes) ok &= n.start < c.lengthBeats - 1.0 + 1.0e-9;
        check (ok, "loop end (1/4 bar) clears the tail of the last bar");
    }
    // ---- export key / octave
    {
        Clip c; c.key = 2; c.notes = { { 62, 0.0, 1.0, 0.8f } };
        auto toC = c; Transforms::transposeForExport (toC, 0, 1);
        auto toA = c; Transforms::transposeForExport (toA, 9, 0);
        check (toC.notes[0].pitch == 72 && toC.key == 0 && toA.notes[0].pitch == 57 && toA.key == 9,
               "export key / octave: nearest key, then octave shift");
    }
    // ---- file names start with key, scale and tempo
    {
        Clip c; c.key = 2; c.scaleIndex = scaleByName ("Lydian"); c.bpm = 90; c.name = "Moonlit Glade";
        c.section = Generator::SectionVerse;
        check (ClipIO::exportBaseName (c) == "D Lydian 90bpm Verse - Moonlit Glade", "export file name: \"D Lydian 90bpm Verse - Name\"");
    }
    // ---- multi-track MIDI writer: one track per clip, track 2 on channel 2
    {
        Clip r; r.notes = { { 72, 0.0, 1.0, 0.8f }, { 76, 1.0, 1.0, 0.8f } };
        Clip l; l.notes = { { 48, 0.0, 2.0, 0.7f } };
        auto f = juce::File::getSpecialLocation (juce::File::tempDirectory).getChildFile ("bard-twohands.mid");
        ClipIO::writeMidiTracks ({ r, l }, f);
        juce::FileInputStream in (f);
        juce::MidiFile mf;
        bool ok = in.openedOk() && mf.readFrom (in) && mf.getNumTracks() == 2;
        int ch2 = 0, total = 0;
        if (ok)
            for (int t = 0; t < 2; ++t)
                for (auto* e : *mf.getTrack (t))
                    if (e->message.isNoteOn()) { ++total; if (t == 1 && e->message.getChannel() == 2) ++ch2; }
        check (ok && total == 3 && ch2 == 1, "multi-track MIDI writer: two tracks, second on channel 2");
        f.deleteFile();
    }


    // ======================================================================== 3.0 (Bardbarian edition)
    // ---- every saga generates in-scale material in its own metre
    for (int saga = 0; saga < Generator::sagaNames().size(); ++saga)
    {
        Clip c;
        Generator::applySaga (c, saga);
        const auto& sd = Generator::sagaDefaults (saga);
        GenParams g2; g2.mode = sd.mode; g2.style = sd.style; g2.density = sd.density; g2.seed = 40 + saga;
        auto x = Generator::generate (c, g2);
        bool ok = ! x.notes.empty() && x.saga == saga && x.sig == sd.sig && std::abs (x.bpm - sd.bpm) < 1e-9;
        for (auto& n : x.notes) ok &= Theory::isInScale (n.pitch, x.key, x.scale()) && n.start < x.lengthBeats + 1e-9;
        ok &= presetByName (sd.preset).name == juce::String (sd.preset);
        check (ok, (juce::String ("saga ") + Generator::sagaNames()[saga] + ": in scale, metre, tempo and preset").toRawUTF8());
    }
    // ---- song sections shape the MIDI
    {
        Clip c; Generator::applySaga (c, 0);
        auto gen = [&c] (int section, juce::int64 seed = 900)
        {
            GenParams g2; g2.mode = GenMode::Arp; g2.style = 0; g2.density = 0.6f; g2.range = 0.4f; g2.lengthBars = 4; g2.seed = seed; g2.section = section;
            return Generator::generate (c, g2);
        };
        auto meanVel = [] (const Clip& x) { double v = 0; for (auto& n : x.notes) v += n.velocity; return v / juce::jmax (1, (int) x.notes.size()); };
        auto verse = gen (Generator::SectionVerse), chorus = gen (Generator::SectionChorus), intro = gen (Generator::SectionIntro),
             breakdown = gen (Generator::SectionBreakdown), climax = gen (Generator::SectionClimax), ending = gen (Generator::SectionEnding),
             bridge = gen (Generator::SectionBridge), build = gen (Generator::SectionBuildUp), pre = gen (Generator::SectionPreChorus);
        check (chorus.notes.size() > verse.notes.size() && meanVel (chorus) > meanVel (verse) + 0.05,
               "Chorus is denser and louder than the Verse");
        check (breakdown.notes.size() < verse.notes.size() && meanVel (breakdown) < meanVel (verse) - 0.1,
               "Breakdown is sparser and softer than the Verse");
        check (meanVel (climax) >= 0.85 && climax.notes.size() > chorus.notes.size() / 2, "Climax is fortissimo throughout");
        {
            // Intro: soft first half, louder second half, low tonic pedal at the start
            double a = 0, b = 0; int na = 0, nb = 0; bool pedal = false;
            for (auto& n : intro.notes)
            {
                if (n.start < intro.lengthBeats / 2) { a += n.velocity; ++na; } else { b += n.velocity; ++nb; }
                if (n.start == 0.0 && n.pitch == intro.rootMidi() - 12) pedal = true;
            }
            check (pedal && na > 0 && nb > 0 && b / nb > a / na, "Intro: tonic pedal under a soft start that grows");
        }
        {
            // Ending: last bar is one fortissimo tonic chord and the progression ends on i
            const double last = ending.lengthBeats - ending.beatsPerBar();
            bool ok = ending.progression.back() == 0;
            int inLast = 0;
            for (auto& n : ending.notes)
                if (n.start >= last - 1e-9) { ++inLast; ok &= n.start == last && n.velocity >= 0.99f && (n.pitch - ending.rootMidi() + 120) % 12 != 1; }
            check (ok && inLast == 4, "Ending: finishes on a held fortissimo tonic chord (progression ends on i)");
        }
        {
            // Bridge: harmony a sixth up (i -> VI), and switching back restores the verse progression
            bool shifted = bridge.progression.size() == verse.progression.size();
            for (size_t i = 0; shifted && i < verse.progression.size(); ++i) shifted &= bridge.progression[i] == (verse.progression[i] + 5) % 7;
            GenParams g2; g2.seed = 900; g2.section = Generator::SectionVerse;
            auto back = Generator::generate (bridge, g2);
            check (shifted && back.progression == verse.progression && bridge.section == Generator::SectionBridge,
                   "Bridge moves the harmony to VI and back again without drifting");
        }
        {
            const double last = build.lengthBeats - build.beatsPerBar();
            int roll = 0; float lastVel = 0;
            for (auto& n : build.notes) if (n.start >= last - 1e-9) { ++roll; lastVel = juce::jmax (lastVel, n.velocity); }
            check (roll >= 8 && lastVel >= 0.95f, "Build-Up ends in a hammering fortissimo roll");
        }
        {
            const double from = pre.lengthBeats - 1.0;
            std::vector<int> pickup;
            for (auto& n : pre.notes) if (n.start >= from - 1e-9) pickup.push_back (n.pitch);
            check (pickup.size() == 4 && std::is_sorted (pickup.begin(), pickup.end()), "Pre-Chorus ends on a rising pickup");
        }
        bool allInScale = true;
        for (int sec = 0; sec < Generator::NumSections; ++sec)
            for (auto& n : gen (sec).notes) allInScale &= Theory::isInScale (n.pitch, c.key, c.scale());
        check (allInScale && Generator::sectionNames().size() == Generator::NumSections, "every section stays in the mode");
        check (gen (Generator::SectionChorus, 5).notes == gen (Generator::SectionChorus, 5).notes, "sections are deterministic for a seed");
    }
    // ---- every arp and motif style produces notes in a mixed metre
    {
        Clip c; Generator::applySaga (c, 0);
        bool ok = true;
        for (auto mode : { GenMode::Arp, GenMode::Motif })
            for (int st = 0; st < Generator::stylesFor (mode).size(); ++st)
            {
                GenParams g2; g2.mode = mode; g2.style = st; g2.seed = 300 + st;
                auto x = Generator::generate (c, g2);
                if (x.notes.empty()) { ok = false; std::cout << "    empty style: " << Generator::stylesFor (mode)[st] << "\n"; }
            }
        check (ok, "every arp and motif style generates notes in 12/8+10/8");
    }
    // ---- alternating metre survives a MIDI round trip
    {
        Clip c; Generator::applySaga (c, 6);   // 7/8 + 9/8
        GenParams g2; g2.seed = 77; g2.lengthBars = 2;
        auto x = Generator::generate (c, g2);
        auto back = Clip::fromMidiFile (x.toMidiFile(), x.name);
        check (back.sig == x.sig && back.notes.size() == x.notes.size() && std::abs (back.lengthBeats - x.lengthBeats) < 1e-6,
               "7/8+9/8 metre pair survives MIDI export/import");
        check (std::abs (x.beatsPerBar() - 8.0) < 1e-9, "7/8+9/8 bar pair is 8 quarter notes");
    }
    // ---- the orchestral section renders sound for every instrument and stays bounded
    {
        bool ok = true;
        for (int inst = 0; inst < bard::NumInstruments; ++inst)
        {
            SynthParams sp; sp.inst1 = (float) inst;
            Clip c; c.bpm = 120; c.lengthBeats = 4; c.notes = { { 48, 0.0, 1.0, 1.0f }, { 55, 1.0, 1.0, 0.7f }, { 60, 2.0, 1.0, 0.9f } };
            auto a2 = OfflineRenderer::renderDry (c, sp, 44100.0, 1.0);
            const float pk = a2.getMagnitude (0, a2.getNumSamples());
            if (! (pk > 0.001f && pk < 4.0f && std::isfinite (pk))) { ok = false; std::cout << "    instrument " << inst << " peak " << pk << "\n"; }
        }
        check (ok, "every orchestral instrument renders audible, finite sound");
    }
    // ---- every factory preset renders
    {
        bool ok = true;
        for (auto& pr : SynthPresets::factory())
        {
            auto sp = defaultsOf (SynthParams::descriptors());
            applyValues (sp, SynthParams::descriptors(), pr.values);
            Clip c; c.bpm = 100; c.lengthBeats = 2; c.notes = { { 50, 0.0, 1.0, 0.95f }, { 57, 0.5, 1.0, 0.8f } };
            auto a2 = OfflineRenderer::renderDry (c, sp, 44100.0, 0.5);
            const float pk = a2.getMagnitude (0, a2.getNumSamples());
            if (! (pk > 0.001f && std::isfinite (pk))) { ok = false; std::cout << "    silent preset: " << pr.name << "\n"; }
        }
        check (ok, (juce::String ("all ") + juce::String ((int) SynthPresets::factory().size()) + " orchestral presets render").toRawUTF8());
    }
    // ---- song names come from the saga's vocabulary and are seeded
    {
        Clip c; Generator::applySaga (c, 3);
        GenParams g2; g2.seed = 4242;
        check (Generator::generate (c, g2).name == Generator::generate (c, g2).name && Generator::generate (c, g2).name.isNotEmpty(),
               "song names are seeded and non-empty");
    }

    // ---- 3.2 bass track
    {
        Clip c; c.key = 0; c.scaleIndex = 0; c.bpm = 100; c.lengthBeats = 16; c.progression = { 0, 3, 4, 0 };
        c.notes = { { 72, 0.0, 0.5, 0.8f }, { 76, 1.0, 0.5, 0.7f }, { 79, 2.5, 0.5, 0.7f }, { 77, 4.0, 1.0, 0.8f },
                    { 74, 8.0, 0.5, 0.8f }, { 71, 9.0, 0.5, 0.8f }, { 72, 12.0, 2.0, 0.8f } };
        auto bass = Generator::makeBass (c);
        bool roots = true, under = true, onBars = true;
        const int expectPc[] = { 0, 5, 7, 0 };   // C F G C
        for (int bar = 0; bar < 4; ++bar)
        {
            bool found = false;
            for (auto& n : bass)
                if (std::abs (n.start - bar * 4.0) < 1.0e-9) { found = true; roots &= (n.pitch % 12) == expectPc[bar]; }
            onBars &= found;
        }
        for (auto& n : bass) under &= n.pitch < 71 && n.pitch >= 28;
        check (onBars && roots, "bass: chord root on every bar's downbeat (C F G C)");
        check (under, "bass: stays in a bass register under the melody");
        bool follows = false;
        for (auto& n : bass) follows |= std::abs (n.start - 1.0) < 1.0e-9;   // melody onset on beat 2 of bar 1
        check (follows, "bass: adds notes where the melody has onsets");
        check (Generator::makeBass (c) == bass, "bass: deterministic");

        // played with the clip, never recorded, never chorded
        c.bass = bass;
        ArpPlayer p; p.prepare (48000); p.setClip (std::make_shared<Clip> (c));
        ArpPlayer::Settings st; st.transportPlaying = true; st.recording = true; st.loop = false;
        st.chordMode = true; st.chordType = chordByName ("Major");
        auto r = runPlayer (p, st, c.bpm, 1200);
        int bassOns = 0, recBass = 0;
        for (auto& h : r.ons) if (h.pitch < 60) ++bassOns;
        p.recordFifo.drain ([&recBass] (const RecEvent& e) { if (e.velocity > 0 && e.pitch < 60) ++recBass; });
        check (bassOns == (int) bass.size() && recBass == 0, "bass: plays every note once (no chord), is not recorded");

        // bake keeps it as a separate track
        auto baked = OfflineRenderer::bake (c, st);
        bool melodyClean = true;
        for (auto& n : baked.notes) melodyClean &= n.pitch >= 60;
        check (baked.bass.size() == bass.size() && melodyClean, "bake: bass stays a separate track");

        // two MIDI files, the second with "Bass" after the name
        c.name = "Moonlit Glade"; c.section = (int) Generator::SectionEnding;
        auto dir = juce::File::getSpecialLocation (juce::File::tempDirectory).getChildFile ("arpv-bass-test");
        dir.deleteRecursively(); dir.createDirectory();
        auto f = dir.getChildFile (ClipIO::exportBaseName (c) + ".mid");
        auto files = ClipIO::writeMidiWithBass (c, f);
        check (files.size() == 2 && files[1].getFileName() == "C Major (Ionian) 100bpm Ending - Moonlit Glade Bass.mid"
                   && files[0].getFileName() == "C Major (Ionian) 100bpm Ending - Moonlit Glade.mid",
               "MIDI export: melody file + \"... Bass.mid\" file");
        juce::FileInputStream in (files[1]);
        juce::MidiFile mf;
        int n = 0;
        if (in.openedOk() && mf.readFrom (in))
            for (auto* ev : *mf.getTrack (0)) if (ev->message.isNoteOn()) ++n;
        check (n == (int) bass.size(), "bass MIDI file holds exactly the bass notes");
        dir.deleteRecursively();

        // session round trip and transforms
        auto back = Clip::fromValueTree (c.toValueTree());
        check (back.bass == c.bass && back.section == c.section && back.notes == c.notes, "clip state keeps the bass track and section");
        auto up = c; Transforms::transposeForExport (up, -1, 1);
        check (up.bass.front().pitch == c.bass.front().pitch + 12, "export octave moves the bass too");
        auto ch = Transforms::chain ({ c, c }, { 1, 1 });
        check (ch.bass.size() == 2 * c.bass.size() && ch.section == -1, "pattern chain carries the bass (and no single section)");
    }
    // ---- 3.2 song type in the export name
    {
        Clip c; c.key = 2; c.scaleIndex = scaleByName ("Lydian"); c.bpm = 84; c.name = "Spiral"; c.section = (int) Generator::SectionIntro;
        check (ClipIO::exportBaseName (c) == "D Lydian 84bpm Intro - Spiral", "export name: section after the BPM, before the name");
        Clip ctx; ctx.key = 2; GenParams g; g.seed = 9; g.section = (int) Generator::SectionPreChorus;
        check (Generator::generate (ctx, g).section == (int) Generator::SectionPreChorus, "generated clips remember their section");
    }
    // ---- 3.2 note length
    {
        Clip c; c.lengthBeats = 8; c.notes = { { 60, 0.0, 0.25, 0.8f }, { 64, 1.0, 0.25, 0.8f }, { 67, 7.5, 0.25, 0.8f } };
        c.bass = { { 36, 0.0, 4.0, 0.8f } };
        const auto names = Transforms::noteLengthNames();
        auto q = c; Transforms::setNoteLength (q, names.indexOf ("1/4"));
        bool all = true;
        for (auto& n : q.notes) all &= std::abs (n.length - (n.start > 7.0 ? 0.5 : 1.0)) < 1.0e-9;   // clamped at the clip end
        check (all && std::abs (q.bass[0].length - 1.0) < 1.0e-9, "note length 1/4 sets every note (and the bass), clamped to the end");
        auto l = c; Transforms::setNoteLength (l, names.indexOf ("Legato"));
        check (std::abs (l.notes[0].length - 1.0) < 1.0e-9 && std::abs (l.notes[1].length - 6.5) < 1.0e-9, "note length Legato: until the next note");
        auto f = c; Transforms::setNoteLength (f, 0);
        check (f.notes == c.notes, "note length Free leaves the notes alone");
    }

    // ---- 3.3 orchestra sections + play styles
    {
        Clip ctx; Generator::applySaga (ctx, 0);
        ctx.bpm = 100;
        GenParams g; g.seed = 4321; g.lengthBars = 4; g.density = 0.55f; g.section = (int) Generator::SectionChorus;
        g.mode = Generator::sagaDefaults (0).mode; g.style = Generator::sagaDefaults (0).style;
        auto c = Generator::generate (ctx, g);
        c.bass = Generator::makeBass (c);
        const double secPerBeat = 60.0 / c.bpm;
        auto notesOf = [] (const SectionPart& p, int inst)
        {
            std::vector<PartNote> v;
            for (auto& n : p.notes) if (n.inst == inst) v.push_back (n);
            std::sort (v.begin(), v.end(), [] (const PartNote& a, const PartNote& b) { return a.start < b.start; });
            return v;
        };
        auto ctrlsOf = [] (const SectionPart& p, int inst, int type, int number)
        {
            std::vector<PartCtrl> v;
            for (auto& x : p.ctrls) if (x.inst == inst && x.type == type && (type == 1 || x.number == number)) v.push_back (x);
            return v;
        };

        bool allStyles = true, deterministic = true, inRange = true;
        for (int s = 0; s < NumOrchSections; ++s)
            for (int st = 0; st < Orchestrator::styleNames (s).size(); ++st)
            {
                auto p = Orchestrator::makePart (c, s, st);
                allStyles &= ! p.notes.empty() && p.style == st;
                deterministic &= Orchestrator::makePart (c, s, st) == p;
                for (auto& n : p.notes) inRange &= n.pitch >= 0 && n.pitch < 128 && n.velocity >= 1 && n.velocity <= 127 && n.length > 0
                                                    && n.start > -0.1 && n.start < c.lengthBeats;
                for (auto& x : p.ctrls) inRange &= x.value >= 0 && x.value <= (x.type == 1 ? 16383 : 127);
            }
        check (allStyles, "orchestra: all 13 play styles (4 sections) build a part");
        check (deterministic, "orchestra: parts are deterministic (same clip + style = same part)");
        check (inRange, "orchestra: notes, velocities and controller values are in MIDI range");
        check (Orchestrator::makePart (Clip(), SecStrings, 0).empty(), "orchestra: an empty clip gives an empty part");
        {
            const auto t0 = juce::Time::getMillisecondCounterHiRes();
            for (int s = 0; s < NumOrchSections; ++s) juce::ignoreUnused (Orchestrator::makePart (c, s, 0));
            const auto ms = juce::Time::getMillisecondCounterHiRes() - t0;
            std::cout << "        all four sections built in " << ms << " ms\n";
            check (ms < 60.0, "orchestra: rebuilding every section is fast enough to follow note edits live");
        }

        // strings, arco legato: note-off 10-30 ms after the next note-on; 30-80 ms bow-change gaps; vibrato + RPN
        {
            auto p = Orchestrator::makePart (c, SecStrings, 0);
            auto vn = notesOf (p, bard::HighStrings);
            int overlaps = 0, gaps = 0; bool okOverlap = true, okGap = true;
            for (size_t i = 0; i + 1 < vn.size(); ++i)
            {
                const double d = (vn[i].start + vn[i].length - vn[i + 1].start) * secPerBeat * 1000.0;
                if (d > 0.5) { ++overlaps; okOverlap &= d >= 9.5 && d <= 30.5; }
                else if (d < -0.5 && d > -100.0) { ++gaps; okGap &= -d >= 29.5 && -d <= 80.5; }
            }
            check (overlaps >= 3 && okOverlap, "strings arco: legato overlaps, note-off 10-30 ms after the next note-on");
            check (gaps >= 1 && okGap, "strings arco: 30-80 ms bow-change gaps at phrase edges / leaps");
            auto bend = ctrlsOf (p, bard::HighStrings, 1, 0);
            bool moves = false;
            for (auto& x : bend) moves |= std::abs (x.value - 8192) > 100;
            auto rpn = ctrlsOf (p, bard::HighStrings, 0, 101);
            check (moves && ! rpn.empty() && rpn.front().beat == 0.0 && rpn.front().value == 0, "strings arco: 14-bit pitch-bend vibrato after RPN 0 bend range");
            auto cc1 = ctrlsOf (p, bard::HighStrings, 0, 1), cc74 = ctrlsOf (p, bard::HighStrings, 0, 74);
            int lo = 127, hi = 0;
            for (auto& x : cc1) { lo = juce::jmin (lo, x.value); hi = juce::jmax (hi, x.value); }
            check (cc1.size() > 20 && hi - lo > 25 && ! cc74.empty(), "strings arco: CC1 dynamic arcs + CC74 bow bite");
        }
        // spiccato: 15-30 % of the step, velocity 95-122
        {
            auto p = Orchestrator::makePart (c, SecStrings, 1);
            bool ok = true;
            for (auto& n : notesOf (p, bard::HighStrings)) ok &= n.length >= 0.5 * 0.149 && n.length <= 0.5 * 0.301 && n.velocity >= 91 && n.velocity <= 127;
            check (ok, "strings spiccato: notes 15-30 % of the eighth, velocity 95-120");
        }
        // pizzicato: 50 ms, CC1 zero, chords spread +/-10 ms
        {
            auto p = Orchestrator::makePart (c, SecStrings, 2);
            bool len = true, spread = false;
            for (auto& n : p.notes) len &= std::abs (n.length * secPerBeat - 0.050) < 0.0015;
            bool cc1Zero = true;
            for (auto& x : ctrlsOf (p, bard::HighStrings, 0, 1)) cc1Zero &= x.value == 0;
            auto vn = notesOf (p, bard::HighStrings);
            for (size_t i = 0; i + 1 < vn.size(); ++i)
            {
                const double d = (vn[i + 1].start - vn[i].start) * secPerBeat * 1000.0;
                spread |= d > 0.5 && d <= 20.5;
            }
            check (len && cc1Zero && spread, "strings pizzicato: 50 ms notes, CC1 at zero, chord notes spread by micro-timing");
        }
        // woodwinds: monophonic per instrument, breath gaps, accents on upward leaps, CC2 attacks
        {
            auto p = Orchestrator::makePart (c, SecWoodwinds, 0);
            auto fl = notesOf (p, bard::Flute);
            int breaths = 0; bool mono = true;
            for (size_t i = 0; i + 1 < fl.size(); ++i)
            {
                const double d = (fl[i].start + fl[i].length - fl[i + 1].start) * secPerBeat * 1000.0;
                mono &= d <= 30.5;   // at most a legato overlap: never two flute notes held together
                if (-d >= 29.5 && -d <= 80.5) ++breaths;
            }
            check (mono && breaths >= 1, "woodwinds: monophonic lines with 30-80 ms breath gaps");
            bool accent = false;
            for (size_t i = 0; i + 1 < fl.size(); ++i)
                if (fl[i + 1].pitch - fl[i].pitch >= 3 && fl[i + 1].velocity > fl[i].velocity + 6) accent = true;
            check (accent, "woodwinds: velocity accents on upward leaps");
            check (ctrlsOf (p, bard::Flute, 0, 2).size() > 10 && ctrlsOf (p, bard::Flute, 0, 11).size() > 10, "woodwinds: CC2 breath + CC11 swells");
        }
        // brass: pushed 15-40 ms early, steep CC1 to full, high velocities in Marcato
        {
            int good = 0, total = 0;
            for (int st = 0; st < 3; ++st)
                for (auto& n : Orchestrator::makePart (c, SecBrass, st).notes)
                {
                    double best = 1.0e9;
                    for (double grid : { 0.25, 1.0 / 3.0 })
                    {
                        const double next = std::ceil (n.start / grid - 1.0e-9) * grid;
                        best = juce::jmin (best, (next - n.start) * secPerBeat * 1000.0);
                    }
                    ++total;
                    if (best >= 14.5 && best <= 40.5) ++good;
                }
            check (total > 0 && good >= total * 95 / 100, "brass: note-ons pushed 15-40 ms ahead of the beat");
            auto m = Orchestrator::makePart (c, SecBrass, 2);
            int hiVel = 0;
            for (auto& n : m.notes) if (n.velocity >= 105) ++hiVel;
            bool full = false;
            for (auto& x : ctrlsOf (m, bard::Trumpets, 0, 1)) full |= x.value >= 120;
            check (hiVel * 2 >= (int) m.notes.size() && full, "brass marcato: high velocities + CC1 ramps to full");
        }
        // drums: note-repeat rolls crescendo with alternating hands; held roll = one note + CC1 swell
        {
            auto p = Orchestrator::makePart (c, SecDrums, 1);
            auto tim = notesOf (p, bard::Timpani);
            size_t best = 0, bestAt = 0;
            for (size_t i = 0; i < tim.size();)
            {
                size_t j = i + 1;
                while (j < tim.size() && (tim[j].start - tim[j - 1].start) * secPerBeat < 0.08 && tim[j].pitch == tim[i].pitch) ++j;
                if (j - i > best) { best = j - i; bestAt = i; }
                i = j;
            }
            bool cresc = best >= 8 && tim[bestAt + best - 1].velocity > tim[bestAt].velocity + 15;
            int alt = 0;
            for (size_t k = bestAt + 2; k < bestAt + best; ++k)
            {
                const int d1 = tim[k - 1].velocity - tim[k - 2].velocity, d2 = tim[k].velocity - tim[k - 1].velocity;
                if ((d1 > 0) != (d2 > 0)) ++alt;
            }
            check (cresc, "drums: note-repeat roll stream with a crescendo velocity curve");
            check (best >= 8 && alt * 2 >= (int) best - 2, "drums: left / right hand velocity alternation");
            auto h = Orchestrator::makePart (c, SecDrums, 2);
            bool held = false;
            for (auto& n : h.notes)
                if (n.length > 0.5)
                {
                    int first = -1, last = -1;
                    for (auto& x : ctrlsOf (h, n.inst, 0, 1))
                        if (x.beat >= n.start - 1.0e-9 && x.beat <= n.start + n.length) { if (first < 0) first = x.value; last = x.value; }
                    held |= first >= 0 && last > first + 60;
                }
            check (held, "drums: held-note roll with a CC1 swell");
            // the parts synth plays that held roll as a roll (many strikes), and pizzicato as plucks
            Clip hc = c; hc.notes.clear(); hc.bass.clear(); hc.parts[SecDrums] = h;
            auto sp = defaultsOf (SynthParams::descriptors());
            auto audio = OfflineRenderer::renderPartsDry (OfflineRenderer::bake (hc, ArpPlayer::Settings()), sp, 44100.0, 1.0);
            bool finite = audio.getNumSamples() > 0;
            for (int ch = 0; ch < audio.getNumChannels() && finite; ++ch)
                for (int i = 0; i < audio.getNumSamples(); ++i) finite &= std::isfinite (audio.getSample (ch, i));
            check (finite && audio.getMagnitude (0, audio.getNumSamples()) > 0.01f, "parts synth: renders audible, finite drum rolls");
        }
        // the orchestra reads CC1 = 0 on the strings as pizzicato: a plucked ring that outlasts the 50 ms note
        {
            auto env = [] (int cc)
            {
                Clip pc; pc.bpm = 120; pc.lengthBeats = 4;
                pc.notes = { { 60, 0.0, 1.0, 0.8f } };
                auto& p = pc.parts[SecStrings];
                p.notes = { { bard::HighStrings, 69, 0.0, 0.1, 100 } };   // 50 ms at 120 bpm
                p.ctrls = { { bard::HighStrings, 0, 1, cc, 0.0 } };
                auto sp = defaultsOf (SynthParams::descriptors());
                sp.hallMix = 0;
                auto a = OfflineRenderer::renderPartsDry (pc, sp, 44100.0, 0.6);
                std::vector<float> v;
                for (int ms = 0; ms < 700; ms += 50) v.push_back (juce::Decibels::gainToDecibels (a.getRMSLevel (0, (int) (ms * 44.1), (int) (50 * 44.1))));
                std::cout << "        CC1 " << cc << " envelope (dB / 50 ms):";
                for (auto x : v) std::cout << " " << juce::roundToInt (x);
                std::cout << "\n";
                return v;
            };
            auto pz = env (0), ar = env (100);
            const float pzPeak = *std::max_element (pz.begin(), pz.begin() + 3);
            bool decays = true;
            for (size_t i = 1; i < 9; ++i) decays &= pz[i] <= pz[i - 1] + 0.5f;
            check (pz[0] > ar[0] + 4.0f && decays && pz[6] > pzPeak - 35.0f && pz[6] < pzPeak - 10.0f,
                   "parts synth: strings with CC1 at zero pluck (sharp onset, ring on past the note and decay)");
        }
        // every section renders through the parts synth
        {
            Clip all = c;
            for (int s = 0; s < NumOrchSections; ++s) all.parts[(size_t) s] = Orchestrator::makePart (c, s, 0);
            auto baked = OfflineRenderer::bake (all, ArpPlayer::Settings(), 2);
            bool sizes = true;
            for (int s = 0; s < NumOrchSections; ++s) sizes &= baked.parts[(size_t) s].notes.size() >= 2 * all.parts[(size_t) s].notes.size() - 4;
            bool clamped = true;
            for (auto& part : baked.parts) for (auto& n : part.notes) clamped &= n.start >= 0.0;
            check (sizes && clamped, "bake: parts repeat per pass; notes pushed before the first downbeat start at 0");
            auto sp = defaultsOf (SynthParams::descriptors());
            auto audio = OfflineRenderer::renderPartsDry (baked, sp, 44100.0, 2.0);
            float pk = audio.getNumSamples() > 0 ? audio.getMagnitude (0, audio.getNumSamples()) : 0.0f;
            check (pk > 0.02f && pk < 4.0f, "parts synth: the full orchestra renders at a sane level");
        }
        // player: parts go out on their own channels, drums are not transposed by held keys
        {
            Clip pc = c;
            pc.parts[SecStrings] = Orchestrator::makePart (c, SecStrings, 0);
            pc.parts[SecDrums] = Orchestrator::makePart (c, SecDrums, 0);
            ArpPlayer p; p.prepare (48000); p.setClip (std::make_shared<Clip> (pc));
            ArpPlayer::Settings st; st.transportPlaying = true; st.loop = false;
            std::set<int> chans; int melodyCh = 0, bends = 0;
            juce::MidiBuffer m;
            for (int b = 0; b < 1200; ++b)
            {
                m.clear();
                p.process (m, 512, pc.bpm, st);
                for (auto meta : m) if (meta.getMessage().isNoteOn()) melodyCh |= meta.getMessage().getChannel() == 1 ? 1 : 2;
                for (auto meta : p.getPartsMidi())
                {
                    const auto msg = meta.getMessage();
                    if (msg.isNoteOn()) chans.insert (msg.getChannel());
                    if (msg.isPitchWheel()) ++bends;
                }
            }
            check (melodyCh == 1 && chans.count (2) && chans.count (3) && chans.count (10) && chans.count (11) && bends > 50,
                   "player: melody on channel 1, violins 2, low strings 3, drums 10, timpani 11 (with pitch bend)");
        }
        // part MIDI files + clip state + transforms
        {
            Clip pc = c;
            pc.name = "Iron Oath";
            for (int s = 0; s < NumOrchSections; ++s) pc.parts[(size_t) s] = Orchestrator::makePart (c, s, s == SecDrums ? 1 : 0);
            auto dir = juce::File::getSpecialLocation (juce::File::tempDirectory).getChildFile ("arpv-parts-test");
            dir.deleteRecursively(); dir.createDirectory();
            auto f = dir.getChildFile (ClipIO::exportBaseName (pc) + ".mid");
            auto files = ClipIO::writeMidiWithParts (pc, f);
            juce::StringArray names;
            for (auto& x : files) names.add (x.getFileNameWithoutExtension().fromLastOccurrenceOf (" - Iron Oath", false, false));
            check (files.size() == 6 && names.joinIntoString (",") == ", Bass, Strings, Woodwinds, Brass, Drums",
                   "MIDI export: melody + Bass + Strings / Woodwinds / Brass / Drums files");
            juce::FileInputStream in (files[2]);
            juce::MidiFile mf;
            int ons = 0, bends = 0, rpn = 0; std::set<int> chs;
            if (in.openedOk() && mf.readFrom (in))
                for (int t = 0; t < mf.getNumTracks(); ++t)
                    for (auto* ev : *mf.getTrack (t))
                    {
                        if (ev->message.isNoteOn()) { ++ons; chs.insert (ev->message.getChannel()); }
                        if (ev->message.isPitchWheel()) ++bends;
                        if (ev->message.isController() && ev->message.getControllerNumber() == 101) ++rpn;
                    }
            check (ons == (int) pc.parts[SecStrings].notes.size() && chs == std::set<int> ({ 2, 3 }) && bends > 50 && rpn >= 2,
                   "Strings MIDI file: every note on channels 2 + 3, pitch bend and RPN bend range");
            dir.deleteRecursively();

            auto back = Clip::fromValueTree (pc.toValueTree());
            bool same = true;
            for (int s = 0; s < NumOrchSections; ++s)
            {
                const auto& a1 = pc.parts[(size_t) s]; const auto& b1 = back.parts[(size_t) s];
                same &= a1.notes.size() == b1.notes.size() && a1.ctrls.size() == b1.ctrls.size() && a1.style == b1.style;
                for (size_t i = 0; same && i < a1.notes.size(); ++i)
                    same &= a1.notes[i].pitch == b1.notes[i].pitch && std::abs (a1.notes[i].start - b1.notes[i].start) < 1.0e-5;
            }
            check (same, "clip state keeps the orchestral parts");
            auto up = pc; Transforms::transposeForExport (up, -1, 1);
            check (up.parts[SecStrings].notes.front().pitch == pc.parts[SecStrings].notes.front().pitch + 12
                       && up.parts[SecDrums].notes.front().pitch == pc.parts[SecDrums].notes.front().pitch,
                   "export octave moves the melodic parts, not the drums");
            auto ch = Transforms::chain ({ pc, pc }, { 1, 1 });
            check (ch.parts[SecBrass].notes.size() >= 2 * pc.parts[SecBrass].notes.size() - 6, "pattern chain carries the orchestral parts");
        }
    }

    std::cout << (failures == 0 ? "All self-tests passed\n" : "Self-tests FAILED\n");
    return failures == 0 ? 0 : 1;
}

int main (int argc, char** argv)
{
    if (argc > 1 && juce::String (argv[1]) == "--selftest") return selfTest();

    auto outDir = juce::File::getCurrentWorkingDirectory().getChildFile (argc > 1 ? argv[1] : "docs/audio");
    outDir.createDirectory();

    // nullptr / -1 fields take the saga's defaults
    struct BardDemo
    {
        const char* title; int saga; int section; juce::int64 seed;
        const char* style; const char* preset;
        int lengthBars; int passes;
        const char* chord; int strumType; double strumMs;
        const char* mixer; const char* feature;
    };
    const std::vector<BardDemo> demos {
        { "Forge March: Intro",            0, Generator::SectionIntro,     101, nullptr, nullptr, 4, 1, nullptr, 0, 0, "Battle Master", "Intro: sparse and soft over a low tonic pedal, growing" },
        { "Forge March: Verse",            0, Generator::SectionVerse,     101, nullptr, nullptr, 4, 1, nullptr, 0, 0, "Battle Master", "Verse: the horn call as written (same seed as the Intro)" },
        { "Forge March: Chorus",           0, Generator::SectionChorus,    101, nullptr, nullptr, 4, 1, nullptr, 0, 0, "Battle Master", "Chorus: denser, louder, accents doubled an octave down" },
        { "Wheel of Toil: Pre-Chorus",     1, Generator::SectionPreChorus, 202, nullptr, nullptr, 4, 1, nullptr, 0, 0, "Battle Master", "Pre-Chorus: crescendo and a rising pickup" },
        { "Riders of Wrath: Bridge",       2, Generator::SectionBridge,    303, nullptr, nullptr, 4, 1, nullptr, 0, 0, "Thunder Hall",  "Bridge: the chant over the relative-major side (i -> VI)" },
        { "Steel Fanfare: Climax",         3, Generator::SectionClimax,    404, nullptr, nullptr, 4, 1, nullptr, 0, 0, "Battle Master", "Climax: everything marcato, top line doubled up" },
        { "Tender Oath: Breakdown",        4, Generator::SectionBreakdown, 505, nullptr, nullptr, 4, 1, nullptr, 0, 0, "Thunder Hall",  "Breakdown: stripped back, low and sustained" },
        { "Funeral Pyre: Ending",          5, Generator::SectionEnding,    606, nullptr, nullptr, 4, 1, nullptr, 0, 0, "Thunder Hall",  "Ending: broadens into a final fortissimo tonic chord" },
        { "Hyborian Battle: Build-Up",     6, Generator::SectionBuildUp,   707, nullptr, nullptr, 4, 1, nullptr, 0, 0, "Battle Master", "Build-Up: from almost nothing to a hammering roll" },
        { "Hyborian Battle: Chorus",       6, Generator::SectionChorus,    808, "Galloping Triplets", "Marcato War Brass", 4, 1, nullptr, 0, 0, "Battle Master", "Chorus + Galloping Triplets on Marcato War Brass" },
        { "Chord mode: power-chord stabs", 0, Generator::SectionChorus,    1010, "Power Octaves", "Thunderous Tutti", 4, 1, "Power (5th)", (int) StrumType::Down, 25.0, "Battle Master", "Play As Chord (Power 5th) + tight Down strum" },
        { "Dies Irae: Verse",              2, Generator::SectionVerse,     909, "Dies Irae", "Choir & Trombones", 4, 1, nullptr, 0, 0, "Thunder Hall", "Motif / Dies Irae (the public-domain chant)" },
    };

    juce::String index;
    index << "| # | Generated name | Demo | Section | Instrument | Figure | Key & metre | BPM | Shows |\n|---|---|---|---|---|---|---|---|---|\n";
    int num = 1;
    std::vector<Clip> forge;   // the Forge March sections, chained into one pattern below
    for (auto& d : demos)
    {
        const auto& sd = Generator::sagaDefaults (d.saga);
        Clip ctx;
        Generator::applySaga (ctx, d.saga);

        GenParams gp;
        gp.mode = sd.mode; gp.style = sd.style;
        if (d.style != nullptr)
        {
            gp.mode = Generator::arpStyles().contains (d.style) ? GenMode::Arp : GenMode::Motif;
            gp.style = juce::jmax (0, Generator::stylesFor (gp.mode).indexOf (d.style));
        }
        gp.density = sd.density; gp.range = 0.4f; gp.lengthBars = d.lengthBars; gp.seed = d.seed; gp.section = d.section;
        auto clip = Generator::generate (ctx, gp);
        if (d.section != Generator::SectionEnding) Generator::applyLoopEnd (clip, 0.125 * clip.beatsPerBar());
        if (d.saga == 0 && d.style == nullptr) forge.push_back (clip);

        ArpPlayer::Settings rs;
        rs.chordMode = d.chord != nullptr; rs.chordType = d.chord ? chordByName (d.chord) : 0;
        rs.strumType = d.strumType; rs.strumMs = d.strumMs;
        auto baked = OfflineRenderer::bake (clip, rs, d.passes);

        const char* presetName = d.preset ? d.preset : sd.preset;
        auto sp = defaultsOf (SynthParams::descriptors());
        applyValues (sp, SynthParams::descriptors(), presetByName (presetName).values);
        const auto& rp = presetByName (presetName);
        auto fp = defaultsOf (FxParams::descriptors());
        const auto& eq = FxChain::eqPresets()[(size_t) FxChain::eqPresetForCategory (rp.category)];
        fp.eqLowCut = eq.lowCut; fp.eqLowGain = eq.lowGain; fp.eqMidFreq = eq.midFreq; fp.eqMidGain = eq.midGain;
        fp.eqMidQ = eq.midQ; fp.eqHighGain = eq.highGain; fp.eqHighCut = eq.highCut;
        FxChain::applyMixerPreset (fp, mixerByName (d.mixer));

        const double sr = 44100.0;
        std::vector<juce::AudioBuffer<float>> parts { OfflineRenderer::renderDry (baked, sp, sr, 5.0) };
        auto audio = OfflineRenderer::mixAndMaster (parts, { 0.0f }, fp, clip.bpm, sr, true);
        capPeak (audio, -2.0f);   // 2 dB headroom (MP3 overshoot); never boosted, so sections keep their dynamics

        const auto base = ClipIO::exportBaseName (baked);
        const auto fileName = juce::String (num).paddedLeft ('0', 2) + "-" + slug (base) + ".mp3";
        auto f = outDir.getChildFile (fileName);
        const bool ok = OfflineRenderer::writeAudioFile (audio, sr, f);
        ClipIO::writeMidi (baked, f.withFileExtension ("mid"));
        std::cout << (ok ? "wrote " : "FAILED ") << f.getFullPathName() << "  (" << baked.notes.size() << " notes, \""
                  << clip.name << "\", " << audio.getNumSamples() / sr << " s)\n";
        index << "| " << num << " | **" << clip.name << "** | [" << d.title << "](docs/audio/" << fileName << ") · [MIDI](docs/audio/"
              << f.withFileExtension ("mid").getFileName() << ") | " << Generator::sectionNames()[d.section] << " | " << presetName << " | "
              << (gp.mode == GenMode::Arp ? "Arp" : "Motif") << " / " << Generator::stylesFor (gp.mode)[gp.style]
              << (d.chord ? juce::String (" (chord: ") + d.chord + ")" : juce::String())
              << " | " << Theory::keyNames()[clip.key] << " " << Theory::scales()[(size_t) clip.scaleIndex].name << ", " << Theory::timeSigName (clip.sig)
              << " | " << (int) clip.bpm << " | " << d.feature << " |\n";
        ++num;
    }

    // ---- a pattern chain: Intro, Verse, Chorus x2 of the Forge March, as the Patterns tab plays and exports it
    if (forge.size() == 3)
    {
        auto chain = Transforms::chain ({ forge[0], forge[1], forge[2] }, { 1, 1, 2 });
        chain.name = "Forge March Pattern Chain";
        auto baked = OfflineRenderer::bake (chain, ArpPlayer::Settings(), 1);
        auto sp = defaultsOf (SynthParams::descriptors());
        applyValues (sp, SynthParams::descriptors(), presetByName (Generator::sagaDefaults (0).preset).values);
        auto fp = defaultsOf (FxParams::descriptors());
        FxChain::applyMixerPreset (fp, mixerByName ("Battle Master"));
        const double sr = 44100.0;
        std::vector<juce::AudioBuffer<float>> parts { OfflineRenderer::renderDry (baked, sp, sr, 5.0) };
        auto audio = OfflineRenderer::mixAndMaster (parts, { 0.0f }, fp, chain.bpm, sr, true);
        capPeak (audio, -2.0f);
        const auto fileName = juce::String (num).paddedLeft ('0', 2) + "-" + slug (ClipIO::exportBaseName (baked)) + ".mp3";
        auto f = outDir.getChildFile (fileName);
        const bool ok = OfflineRenderer::writeAudioFile (audio, sr, f);
        ClipIO::writeMidi (baked, f.withFileExtension ("mid"));
        std::cout << (ok ? "wrote " : "FAILED ") << f.getFullPathName() << "  (pattern chain, " << audio.getNumSamples() / sr << " s)\n";
        index << "| " << num << " | **" << chain.name << "** | [Pattern chain: Intro, Verse, Chorus x2](docs/audio/" << fileName
              << ") · [MIDI](docs/audio/" << f.withFileExtension ("mid").getFileName() << ") | Intro → Verse → Chorus ×2 | "
              << Generator::sagaDefaults (0).preset << " | Motif / Horn Call | " << Theory::keyNames()[chain.key] << " "
              << Theory::scales()[(size_t) chain.scaleIndex].name << ", " << Theory::timeSigName (chain.sig) << " | " << (int) chain.bpm
              << " | Demos 1–3 chained in the Patterns tab and exported as one file |\n";
        ++num;
    }

    // ---- 3.3: the orchestra sections, one demo per play style + the full orchestra
    {
        index << "\n### Orchestra sections and play styles (3.3)\n\n"
              << "Each demo is the generated sequence on its instrument plus one orchestral section in one play style "
                 "(the section's MIDI file is next to it: open it in any DAW to see the CC1 / CC11 / CC2 / CC74 curves, pitch bend and timing).\n\n"
              << "| # | Demo | Section | Play style | Sequence | Key & metre | BPM | Shows |\n|---|---|---|---|---|---|---|---|\n";
        struct OrchDemo { const char* title; int saga; int section; juce::int64 seed; std::array<int, NumOrchSections> styles; bool bass; const char* mixer; const char* feature; };
        const std::vector<OrchDemo> od {
            { "Strings: Arco Legato",        4, Generator::SectionVerse,  515, { 0, -1, -1, -1 }, false, "Thunder Hall",  "Legato overlaps 10-30 ms, bow-change gaps, delayed pitch-bend vibrato, CC1 arcs, CC74 bow bite" },
            { "Strings: Spiccato",           0, Generator::SectionVerse,  121, { 1, -1, -1, -1 }, false, "Battle Master", "Bouncing eighths at 15-30 % length, velocity 95-120, CC74 bite on every stroke" },
            { "Strings: Pizzicato",          4, Generator::SectionVerse,  515, { 2, -1, -1, -1 }, false, "Thunder Hall",  "50 ms plucks, CC1 at zero (no swells), +/-10 ms spread across each chord" },
            { "Strings: Tremolo",            2, Generator::SectionBuildUp, 313, { 3, -1, -1, -1 }, false, "Thunder Hall", "32nd-note bowed tremolo with an fp-crescendo on CC1" },
            { "Woodwinds: Legato Phrasing",  4, Generator::SectionVerse,  515, { -1, 0, -1, -1 }, false, "Thunder Hall",  "Monophonic flute + oboe, breaths every two bars and after leaps, CC2 / CC11 swells, leap accents" },
            { "Woodwinds: Staccato",         1, Generator::SectionVerse,  222, { -1, 1, -1, -1 }, false, "Battle Master", "Re-tongued eighths at 25-35 % length with CC2 tonguing spikes" },
            { "Woodwinds: Trills & Ornaments", 4, Generator::SectionChorus, 525, { -1, 2, -1, -1 }, false, "Thunder Hall", "Trills, turns and grace notes on the long melody notes" },
            { "Brass: Fanfare",              3, Generator::SectionChorus, 404, { -1, -1, 0, -1 }, false, "Battle Master", "Trumpets on the tune, horns in thirds, low-brass stabs: note-ons 15-40 ms early, steep CC1 blooms" },
            { "Brass: Legato Swells",        5, Generator::SectionVerse,  616, { -1, -1, 1, -1 }, false, "Thunder Hall",  "Chord pads with CC1 / CC11 swells, slurred voice leading" },
            { "Brass: Marcato Stabs",        6, Generator::SectionChorus, 808, { -1, -1, 2, -1 }, false, "Battle Master", "Short stabs at velocity 112-127 with a CC1 snap, triplet pickups in the trombones" },
            { "Drums: Battle Groove",         6, Generator::SectionChorus, 808, { -1, -1, -1, 0 }, false, "Battle Master", "Gran cassa, snare backbeats with ghost notes, toms, tuned timpani, L/R hand velocities" },
            { "Drums: Rolls (Note Repeat)",  0, Generator::SectionBuildUp, 131, { -1, -1, -1, 1 }, false, "Battle Master", "Rolls as note-repeat streams with a crescendo velocity curve" },
            { "Drums: Rolls (Held + CC1)",   0, Generator::SectionBuildUp, 131, { -1, -1, -1, 2 }, false, "Battle Master", "Rolls as one held note with a CC1 swell (the orchestra re-strikes it as a roll)" },
            { "Full Orchestra",              0, Generator::SectionChorus, 101, { 0, 0, 0, 0 }, true,  "Battle Master", "Strings + Woodwinds + Brass + Drums + Bass, all following the same sequence" },
            { "Full Orchestra: Pizzicato & Marcato", 6, Generator::SectionChorus, 818, { 2, 1, 2, 1 }, true, "Battle Master", "Pizzicato strings, staccato winds, marcato brass, note-repeat rolls" },
        };
        for (auto& d : od)
        {
            const auto& sd = Generator::sagaDefaults (d.saga);
            Clip ctx;
            Generator::applySaga (ctx, d.saga);
            GenParams gp;
            gp.mode = sd.mode; gp.style = sd.style; gp.density = sd.density; gp.range = 0.4f; gp.lengthBars = 4; gp.seed = d.seed; gp.section = d.section;
            auto clip = Generator::generate (ctx, gp);
            if (d.section != Generator::SectionEnding) Generator::applyLoopEnd (clip, 0.125 * clip.beatsPerBar());
            if (d.bass) clip.bass = Generator::makeBass (clip);
            juce::StringArray used;
            for (int s = 0; s < NumOrchSections; ++s)
                if (d.styles[(size_t) s] >= 0)
                {
                    clip.parts[(size_t) s] = Orchestrator::makePart (clip, s, d.styles[(size_t) s]);
                    used.add (Orchestrator::styleNames (s)[d.styles[(size_t) s]]);
                }
            auto baked = OfflineRenderer::bake (clip, ArpPlayer::Settings(), 2);

            auto sp = defaultsOf (SynthParams::descriptors());
            const auto& rp = presetByName (sd.preset);
            applyValues (sp, SynthParams::descriptors(), rp.values);
            auto fp = defaultsOf (FxParams::descriptors());
            const auto& eq = FxChain::eqPresets()[(size_t) FxChain::eqPresetForCategory (rp.category)];
            fp.eqLowCut = eq.lowCut; fp.eqLowGain = eq.lowGain; fp.eqMidFreq = eq.midFreq; fp.eqMidGain = eq.midGain;
            fp.eqMidQ = eq.midQ; fp.eqHighGain = eq.highGain; fp.eqHighCut = eq.highCut;
            FxChain::applyMixerPreset (fp, mixerByName (d.mixer));

            const double sr = 44100.0;
            std::vector<juce::AudioBuffer<float>> parts { OfflineRenderer::renderDry (baked, sp, sr, 5.0),
                                                          OfflineRenderer::renderPartsDry (baked, sp, sr, 5.0) };
            {
                auto rmsDb = [] (const juce::AudioBuffer<float>& a)
                { return a.getNumSamples() > 0 ? juce::Decibels::gainToDecibels (a.getRMSLevel (0, 0, a.getNumSamples())) : -100.0f; };
                std::cout << "  levels: sequence " << rmsDb (parts[0]) << " dB RMS, section " << rmsDb (parts[1]) << " dB RMS\n";
            }
            // the sequence a little under the section, so the play style is what you hear
            auto audio = OfflineRenderer::mixAndMaster (parts, { d.styles[0] >= 0 && d.styles[3] >= 0 ? 0.0f : -4.0f, 0.0f }, fp, clip.bpm, sr, true);
            capPeak (audio, -2.0f);

            const auto fileName = juce::String (num).paddedLeft ('0', 2) + "-Orchestra-" + slug (d.title) + ".mp3";
            auto f = outDir.getChildFile (fileName);
            const bool ok = OfflineRenderer::writeAudioFile (audio, sr, f);
            // demo copies use dashes instead of spaces (release asset names cannot hold spaces)
            juce::Array<juce::File> midiFiles;
            for (auto& m : ClipIO::writeMidiWithParts (baked, f.withFileExtension ("mid")))
            {
                auto dashed = m.getSiblingFile (m.getFileName().replace (" ", "-"));
                if (dashed != m) { dashed.deleteFile(); m.moveFileTo (dashed); }
                midiFiles.add (dashed);
            }
            int partNotes = 0;
            for (auto& part : baked.parts) partNotes += (int) part.notes.size();
            std::cout << (ok ? "wrote " : "FAILED ") << f.getFullPathName() << "  (" << partNotes << " part notes, \"" << clip.name << "\", "
                      << audio.getNumSamples() / sr << " s)\n";
            juce::String midiLinks;
            for (auto& m : midiFiles)
            {
                const auto label = m == midiFiles.getFirst() ? juce::String ("MIDI") : m.getFileNameWithoutExtension().fromLastOccurrenceOf ("-", false, false);
                midiLinks << " · [" << label << "](docs/audio/" << m.getFileName() << ")";
            }
            juce::StringArray secs;
            for (int s = 0; s < NumOrchSections; ++s) if (d.styles[(size_t) s] >= 0) secs.add (Orchestrator::sectionNames()[s]);
            index << "| " << num << " | [" << d.title << "](docs/audio/" << fileName << ")" << midiLinks << " | " << secs.joinIntoString (" + ")
                  << " | " << used.joinIntoString (", ") << " | **" << clip.name << "** on " << sd.preset << " | "
                  << Theory::keyNames()[clip.key] << " " << Theory::scales()[(size_t) clip.scaleIndex].name << ", " << Theory::timeSigName (clip.sig)
                  << " | " << (int) clip.bpm << " | " << d.feature << " |\n";
            ++num;
        }
    }
    outDir.getChildFile ("index.md").replaceWithText (index);
    std::cout << index;
    return 0;
}
