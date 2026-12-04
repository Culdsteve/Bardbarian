// Headless demo renderer: uses the exact Bardbarian engine (generator, names, hybrid synth,
// FX chain, chord-play player and MP3 encoder) to produce the audio demos in docs/audio.
#include "Engine/Generator.h"
#include "Engine/Transforms.h"
#include "Engine/SynthPresets.h"
#include "Engine/OfflineRenderer.h"
#include "Engine/Mixer.h"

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

struct Demo
{
    const char* title;
    const char* preset;
    GenMode mode;
    const char* style;
    const char* scale;
    int key;
    double bpm;
    const char* progression;
    float density, range;
    int bars;
    juce::int64 seed;
    int passes;
    const char* chord;     // nullptr = normal playback
    double speed;
    TimeSig sig;
    // 1.1 options
    int strumType = 0;
    double strumMs = 0;
    float strumVary = 0;
    int octave = 0;
    std::vector<int> keyOffsets {};  // held keys relative to the clip root (keyed playback)
    bool echo = false;
    int mixerPreset = -1;            // -1 = default mixer settings
    const char* feature = "";
};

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
    // ---- left hand matches the right hand
    {
        Clip rctx; rctx.key = 2; rctx.scaleIndex = scaleByName ("Lydian"); rctx.bpm = 84; rctx.progression = Theory::parseProgression ("I II vi V");
        GenParams g2; g2.seed = 7; g2.lengthBars = 4;
        auto rh = Generator::generate (rctx, g2);
        GenParams lg; lg.seed = 8; lg.density = 0.4f; lg.range = 0.2f;
        auto lh = Generator::generateLeftHand (rh, lg, 1);
        double avgR = 0, avgL = 0;
        for (auto& n : rh.notes) avgR += n.pitch;
        for (auto& n : lh.notes) avgL += n.pitch;
        avgR /= juce::jmax (1, (int) rh.notes.size()); avgL /= juce::jmax (1, (int) lh.notes.size());
        bool inKey = ! lh.notes.empty();
        for (auto& n : lh.notes) inKey &= Theory::isInScale (n.pitch, rh.key, rh.scale());
        check (lh.key == rh.key && lh.scaleIndex == rh.scaleIndex && lh.bpm == rh.bpm && lh.progression == rh.progression
               && lh.lengthBeats == rh.lengthBeats && inKey && avgL < avgR - 6, "left hand matches the right hand (key, chords, length) and sits lower");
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
        check (ClipIO::exportBaseName (c) == "D Lydian 90bpm - Moonlit Glade", "export file name: \"D Lydian 90bpm - Name\"");
    }
    // ---- two-hand MIDI: one track per hand, left hand on channel 2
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
        check (ok && total == 3 && ch2 == 1, "two-hand MIDI export: two tracks, left hand on channel 2");
        f.deleteFile();
    }


    // ======================================================================== 3.0 (Bardbarian edition)
    // ---- every saga generates in-scale material for both hands, in its own metre
    for (int saga = 0; saga < Generator::sagaNames().size(); ++saga)
    {
        Clip c;
        Generator::applySaga (c, saga);
        const auto& sd = Generator::sagaDefaults (saga);
        GenParams g2; g2.mode = sd.rhMode; g2.style = sd.rhStyle; g2.density = sd.density; g2.seed = 40 + saga;
        auto rh = Generator::generate (c, g2);
        GenParams lg; lg.mode = sd.lhMode; lg.style = sd.lhStyle; lg.density = sd.lhDensity; lg.seed = 50 + saga;
        auto lh = Generator::generateLeftHand (rh, lg, 1);
        bool ok = ! rh.notes.empty() && ! lh.notes.empty() && rh.saga == saga && rh.sig == sd.sig && std::abs (rh.bpm - sd.bpm) < 1e-9;
        for (auto& n : rh.notes) ok &= Theory::isInScale (n.pitch, rh.key, rh.scale()) && n.start < rh.lengthBeats + 1e-9;
        // Tritone Stabs is deliberately chromatic (root + tritone): everything else stays in the mode
        const bool chromatic = sd.lhMode == GenMode::Arp && Generator::arpStyles()[sd.lhStyle] == "Tritone Stabs";
        for (auto& n : lh.notes) ok &= chromatic || Theory::isInScale (n.pitch, lh.key, lh.scale());
        ok &= presetByName (sd.rhPreset).name == juce::String (sd.rhPreset) && presetByName (sd.lhPreset).name == juce::String (sd.lhPreset);
        check (ok, (juce::String ("saga ") + Generator::sagaNames()[saga] + ": both hands in scale, metre, tempo and presets").toRawUTF8());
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

    std::cout << (failures == 0 ? "All self-tests passed\n" : "Self-tests FAILED\n");
    return failures == 0 ? 0 : 1;
}

int main (int argc, char** argv)
{
    if (argc > 1 && juce::String (argv[1]) == "--selftest") return selfTest();

    auto outDir = juce::File::getCurrentWorkingDirectory().getChildFile (argc > 1 ? argv[1] : "docs/audio");
    outDir.createDirectory();

    // Two-hand demos. nullptr / -1 fields take the saga's defaults.
    struct BardDemo
    {
        const char* title; int saga; juce::int64 seed;
        const char* rhStyle; const char* rhPreset; const char* lhStyle; const char* lhPreset;
        int lengthBars; int passes;
        const char* chord; const char* lhChord; int strumType; double strumMs;
        const char* mixer; const char* feature;
    };
    const std::vector<BardDemo> demos {
        { "Forge March: horn call over gear ostinato",  0, 101, nullptr, nullptr, nullptr, nullptr, 4, 2, nullptr, nullptr, 0, 0, "Battle Master", "12/8+10/8 mixed metre, Thunder Horns + Thunder Low Strings" },
        { "Wheel of Toil: hammer & anvil",               1, 202, nullptr, nullptr, nullptr, nullptr, 4, 2, nullptr, nullptr, 0, 0, "Battle Master", "Grinding Wheel strings over timpani & gran cassa power octaves" },
        { "Riders of Wrath: barked chant",               2, 303, nullptr, nullptr, nullptr, nullptr, 4, 2, nullptr, nullptr, 0, 0, "Thunder Hall",  "D Phrygian 4/4+3/4, Chant of Doom choir, tritone tuba stabs" },
        { "Steel Fanfare: heroic call",                  3, 404, nullptr, nullptr, nullptr, nullptr, 4, 2, nullptr, nullptr, 0, 0, "Battle Master", "Heroic Fanfare brass over a war-timpani roll" },
        { "Tender Oath: love theme",                     4, 505, nullptr, nullptr, nullptr, nullptr, 4, 2, nullptr, nullptr, 0, 0, "Thunder Hall",  "The quiet contrast: solo oboe over open-fifth strings" },
        { "Funeral Pyre: leitmotif chorale",             5, 606, nullptr, nullptr, nullptr, nullptr, 4, 1, nullptr, nullptr, 0, 0, "Thunder Hall",  "Composer leitmotif A sung by the Funeral Choir, Pyre Chorale below" },
        { "Hyborian Battle: 7/8+9/8 onslaught",          6, 707, nullptr, nullptr, nullptr, nullptr, 4, 2, nullptr, nullptr, 0, 0, "Battle Master", "Battle Strings ostinato, Battle Drums on the left hand" },
        { "Galloping triplets, brass doubled",           6, 808, "Galloping Triplets", "Marcato War Brass", "Power Octaves", "Doom Tuba", 4, 2, nullptr, nullptr, 0, 0, "Battle Master", "Arp / Galloping Triplets on a 1/3 grid" },
        { "Dies Irae for choir & trombones",             2, 909, "Dies Irae", "Choir & Trombones", "Timpani Roll", "War Timpani", 4, 1, nullptr, nullptr, 0, 0, "Thunder Hall", "Motif / Dies Irae (the public-domain chant), Choir & Trombones" },
        { "Chord mode: power-chord horn stabs",          0, 1010, "Power Octaves", "Thunderous Tutti", "Gear Ostinato", "Battle Drums", 4, 2, "Power (5th)", nullptr, (int) StrumType::Down, 25.0, "Battle Master", "Play As Chord (Power 5th) + tight Down strum on the Tutti" },
        { "Score ostinato from the composer",            1, 1111, "Score Ostinato", "Battle Strings", "Hammer & Anvil", "Anvil Forge", 4, 2, nullptr, nullptr, 0, 0, "Battle Master", "Arp / Score Ostinato: the string part of a composed cue" },
        { "Leitmotif B, steel & thunder",                3, 1212, "Leitmotif B (Score)", "Steel & Thunder", "Open Fifths", "Low Strings Ostinato", 4, 1, nullptr, nullptr, 0, 0, "Thunder Hall", "Motif / Leitmotif B from the composer, Steel & Thunder tutti" },
    };

    juce::String index;
    index << "| # | Generated name | Demo | Right hand + left hand | Figure | Key & metre | BPM | Shows |\n|---|---|---|---|---|---|---|---|\n";
    int num = 1;
    for (auto& d : demos)
    {
        const auto& sd = Generator::sagaDefaults (d.saga);
        Clip ctx;
        Generator::applySaga (ctx, d.saga);

        GenParams gp;
        gp.mode = sd.rhMode; gp.style = sd.rhStyle;
        if (d.rhStyle != nullptr)
        {
            const bool isArp = Generator::arpStyles().contains (d.rhStyle);
            gp.mode = isArp ? GenMode::Arp : GenMode::Motif;
            gp.style = juce::jmax (0, Generator::stylesFor (gp.mode).indexOf (d.rhStyle));
        }
        gp.density = sd.density; gp.range = 0.4f; gp.lengthBars = d.lengthBars; gp.seed = d.seed;
        auto rh = Generator::generate (ctx, gp);

        GenParams lg;
        lg.mode = sd.lhMode; lg.style = sd.lhStyle;
        if (d.lhStyle != nullptr)
        {
            const bool isArp = Generator::arpStyles().contains (d.lhStyle);
            lg.mode = isArp ? GenMode::Arp : GenMode::Motif;
            lg.style = juce::jmax (0, Generator::stylesFor (lg.mode).indexOf (d.lhStyle));
        }
        lg.density = sd.lhDensity; lg.range = 0.25f; lg.seed = d.seed + 1;
        auto lh = Generator::generateLeftHand (rh, lg, 1);
        Generator::applyLoopEnd (rh, 0.125 * rh.beatsPerBar());

        ArpPlayer::Settings rs;
        rs.chordMode = d.chord != nullptr; rs.chordType = d.chord ? chordByName (d.chord) : 0;
        rs.strumType = d.strumType; rs.strumMs = d.strumMs;
        auto ls = rs;
        ls.chordMode = d.lhChord != nullptr; ls.chordType = d.lhChord ? chordByName (d.lhChord) : 0;
        ls.strumType = 0;
        std::vector<Clip> baked { OfflineRenderer::bake (rh, rs, d.passes), OfflineRenderer::bake (lh, ls, d.passes) };

        const char* rhName = d.rhPreset ? d.rhPreset : sd.rhPreset;
        const char* lhName = d.lhPreset ? d.lhPreset : sd.lhPreset;
        auto spOf = [] (const char* name)
        {
            auto sp = defaultsOf (SynthParams::descriptors());
            applyValues (sp, SynthParams::descriptors(), presetByName (name).values);
            return sp;
        };
        const auto& rp = presetByName (rhName);
        auto fp = defaultsOf (FxParams::descriptors());
        const auto& eq = FxChain::eqPresets()[(size_t) FxChain::eqPresetForCategory (rp.category)];
        fp.eqLowCut = eq.lowCut; fp.eqLowGain = eq.lowGain; fp.eqMidFreq = eq.midFreq; fp.eqMidGain = eq.midGain;
        fp.eqMidQ = eq.midQ; fp.eqHighGain = eq.highGain; fp.eqHighCut = eq.highCut;
        FxChain::applyMixerPreset (fp, mixerByName (d.mixer));

        const double sr = 44100.0;
        std::vector<juce::AudioBuffer<float>> parts { OfflineRenderer::renderDry (baked[0], spOf (rhName), sr, 5.0),
                                                      OfflineRenderer::renderDry (baked[1], spOf (lhName), sr, 5.0) };
        auto audio = OfflineRenderer::mixAndMaster (parts, { 0.0f, -2.0f }, fp, rh.bpm, sr, true);
        OfflineRenderer::normalise (audio, -2.0f);   // 2 dB headroom: MP3 encoding adds inter-sample overshoot

        const auto base = ClipIO::exportBaseName (baked[0]);
        const auto fileName = juce::String (num).paddedLeft ('0', 2) + "-" + slug (base) + ".mp3";
        auto f = outDir.getChildFile (fileName);
        const bool ok = OfflineRenderer::writeAudioFile (audio, sr, f);
        ClipIO::writeMidiTracks (baked, f.withFileExtension ("mid"));
        std::cout << (ok ? "wrote " : "FAILED ") << f.getFullPathName() << "  (RH " << baked[0].notes.size() << " / LH "
                  << baked[1].notes.size() << " notes, \"" << rh.name << "\", " << audio.getNumSamples() / sr << " s)\n";
        index << "| " << num << " | **" << rh.name << "** | [" << d.title << "](docs/audio/" << fileName << ") · [MIDI](docs/audio/"
              << f.withFileExtension ("mid").getFileName() << ") | " << rhName << " + " << lhName << " | "
              << (gp.mode == GenMode::Arp ? "Arp" : "Motif") << " / " << Generator::stylesFor (gp.mode)[gp.style]
              << (d.chord ? juce::String (" (chord: ") + d.chord + ")" : juce::String())
              << " | " << Theory::keyNames()[rh.key] << " " << Theory::scales()[(size_t) rh.scaleIndex].name << ", " << Theory::timeSigName (rh.sig)
              << " | " << (int) rh.bpm << " | " << d.feature << " |\n";
        ++num;
    }
    outDir.getChildFile ("index.md").replaceWithText (index);
    std::cout << index;
    return 0;
}
