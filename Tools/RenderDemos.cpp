#include <set>
// Headless demo renderer: uses the exact Bardbarian engine (generator, names, hybrid synth,
// FX chain, chord-play player and MP3 encoder) to produce the audio demos in docs/audio.
#include "Engine/Generator.h"
#include "Engine/ExtraModes.h"
#include "Engine/HostedPresets.h"
#include <array>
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

    // ---- 3.3 bar select
    {
        Clip ctx; Generator::applySaga (ctx, 0);
        GenParams g; g.seed = 41; g.lengthBars = 4; g.density = 0.7f;
        auto a = Generator::generate (ctx, g);
        a.bass = Generator::makeBass (a); a.drums = Generator::makeDrums (a, 41);
        g.seed = 42;
        auto b = Generator::generate (ctx, g);
        b.bass = Generator::makeBass (b); b.drums = Generator::makeDrums (b, 42);
        const int bar = 2;
        double b0, b1; Transforms::barRange (a, bar, b0, b1);
        auto outside = [&] (const std::vector<Note>& v)
        {
            std::vector<Note> o;
            for (auto& n : v) if (n.start < b0 - 1.0e-9 || n.start >= b1 - 1.0e-9) o.push_back (n);
            return o;
        };
        auto inside = [&] (const std::vector<Note>& v)
        {
            std::vector<Note> o;
            for (auto& n : v) if (n.start >= b0 - 1.0e-9 && n.start < b1 - 1.0e-9) o.push_back (n);
            return o;
        };
        auto m = Transforms::mergeBar (a, b, bar);
        check (outside (m.notes) == outside (a.notes) && outside (m.bass) == outside (a.bass) && outside (m.drums) == outside (a.drums),
               "bar merge leaves every other bar untouched (melody, bass and drums)");
        bool inB = ! inside (m.notes).empty() && inside (m.notes).size() == inside (b.notes).size() && inside (m.drums).size() == inside (b.drums).size();
        for (auto& n : inside (m.notes)) inB &= n.start + n.length <= b1 + 1.0e-9;
        check (inB, "bar merge takes the new bar's notes and drums, cut at the bar line");
        check (Transforms::mergeBar (a, b, -1).notes == b.notes, "no bar selected: the whole clip changes");
        auto t = a;
        Transforms::applyInBar (t, bar, [] (Clip& c) { Transforms::moveTime (c, 3); });
        bool wrapped = outside (t.notes) == outside (a.notes) && inside (t.notes).size() == inside (a.notes).size() && t.drums == a.drums;
        for (auto& n : inside (t.notes)) wrapped &= n.start >= b0 - 1.0e-9 && n.start < b1;
        check (wrapped, "arrows inside a bar wrap inside the bar, other bars (and the drums) untouched");
        auto q = a;
        Transforms::applyInBar (q, 0, [] (Clip& c) { c.notes.clear(); c.bass.clear(); c.drums.clear(); });
        double c0, c1; Transforms::barRange (a, 0, c0, c1);
        bool cleared = true;
        for (auto* v : { &q.notes, &q.bass, &q.drums }) for (auto& n : *v) cleared &= n.start >= c1 - 1.0e-9;
        check (cleared && q.notes.size() < a.notes.size() && q.drums.size() < a.drums.size(), "Clear in bar 1 empties only bar 1");
    }
    // ---- 3.3 battle drums
    {
        static const int kit[] = { 36, 38, 40, 41, 43, 45, 47, 48, 49, 52, 54, 56 };
        auto sagaClip = [] (int saga, int section, juce::int64 seed)
        {
            Clip ctx; Generator::applySaga (ctx, saga);
            const auto& sd = Generator::sagaDefaults (saga);
            GenParams g; g.mode = sd.mode; g.style = sd.style; g.density = sd.density; g.seed = seed; g.lengthBars = 4; g.section = section;
            return Generator::generate (ctx, g);
        };
        bool inKit = true, everySaga = true, det = true;
        std::vector<std::vector<Note>> per;
        for (int saga = 0; saga < Generator::sagaNames().size(); ++saga)
        {
            auto c = sagaClip (saga, Generator::SectionVerse, 300 + saga);
            auto d = Generator::makeDrums (c, 7);
            everySaga &= ! d.empty();
            det &= d == Generator::makeDrums (c, 7);
            for (auto& n : d) inKit &= std::find (std::begin (kit), std::end (kit), n.pitch) != std::end (kit) && n.start < c.lengthBeats;
            per.push_back (d);
        }
        check (everySaga && inKit, "drums: every saga gets a groove on the orchestra's percussion keys");
        check (det, "drums: deterministic for a seed");
        auto has = [] (const std::vector<Note>& d, int p) { for (auto& n : d) if (n.pitch == p) return true; return false; };
        auto maxVel = [] (const std::vector<Note>& d) { float v = 0; for (auto& n : d) v = juce::jmax (v, n.velocity); return v; };
        check (has (per[1], 56) && has (per[1], 54) && has (per[2], 52) && has (per[0], 47) && maxVel (per[4]) < 0.45f,
               "drums follow the saga: Wheel of Toil anvils, Riders tam-tam, Forge March tenor drum, Tender Oath soft");
        // sections
        auto c = sagaClip (0, Generator::SectionEnding, 77);
        auto end = Generator::makeDrums (c, 3);
        const double lastBar = (c.numBars() - 1) * c.beatsPerBar();
        std::vector<Note> fin;
        for (auto& n : end) if (n.start >= lastBar - 1.0e-9) fin.push_back (n);
        bool oneHit = fin.size() == 3;
        for (auto& n : fin) oneHit &= std::abs (n.start - fin[0].start) < 1.0e-9 && n.velocity >= 0.99f && (n.pitch == 36 || n.pitch == 49 || n.pitch == 52);
        check (oneHit, "drums: the Ending closes on one huge gran cassa + cymbal + tam-tam hit");
        auto bu = sagaClip (3, Generator::SectionBuildUp, 88);
        auto roll = Generator::makeDrums (bu, 3);
        const double bpb = bu.beatsPerBar();
        int nFirst = 0, nLast = 0; float vFirst = 0, vLast = 0;
        for (auto& n : roll)
        {
            if (n.start < bpb) { ++nFirst; vFirst += n.velocity; }
            if (n.start >= (bu.numBars() - 1) * bpb) { ++nLast; vLast += n.velocity; }
        }
        check (nLast > nFirst * 2 && vLast / juce::jmax (1, nLast) > vFirst / juce::jmax (1, nFirst) + 0.2f,
               "drums: the Build-Up snare roll gets denser and louder");
        auto verse = Generator::makeDrums (sagaClip (6, Generator::SectionVerse, 99), 3);
        auto brk = Generator::makeDrums (sagaClip (6, Generator::SectionBreakdown, 99), 3);
        auto cho = Generator::makeDrums (sagaClip (6, Generator::SectionChorus, 99), 3);
        check (brk.size() * 4 < verse.size() && cho.size() > verse.size() && has (cho, 49),
               "drums: Breakdown almost silent, Chorus adds snares and cymbals");

        // playback: channel 10, every hit once, never recorded, never chorded or transposed
        auto pc = sagaClip (6, Generator::SectionVerse, 99);
        pc.drums = verse;
        pc.bpm = 160;
        ArpPlayer p; p.prepare (48000); p.setClip (std::make_shared<Clip> (pc));
        ArpPlayer::Settings st; st.transportPlaying = true; st.recording = true; st.loop = false;
        st.chordMode = true; st.chordType = chordByName ("Major"); st.octave = 1;
        juce::MidiBuffer mb;
        int drumOns = 0, wrongPitch = 0, recDrums = 0;
        const int blocks = (int) (pc.lengthBeats * 60.0 / pc.bpm * 48000.0 / 512.0) + 40;
        for (int b = 0; b < blocks; ++b)
        {
            mb.clear();
            p.process (mb, 512, pc.bpm, st);
            for (auto meta : mb)
            {
                auto msg = meta.getMessage();
                if (msg.isNoteOn() && msg.getChannel() == 10)
                {
                    ++drumOns;
                    if (std::find (std::begin (kit), std::end (kit), msg.getNoteNumber()) == std::end (kit)) ++wrongPitch;
                }
            }
        }
        p.recordFifo.drain ([&] (const RecEvent& e) { if (e.velocity > 0) ++recDrums; });
        {
            // the same clip without drums records exactly as many notes
            auto nd = pc; nd.drums.clear();
            ArpPlayer p2; p2.prepare (48000); p2.setClip (std::make_shared<Clip> (nd));
            for (int b = 0; b < blocks; ++b) { mb.clear(); p2.process (mb, 512, nd.bpm, st); }
            p2.recordFifo.drain ([&] (const RecEvent& e) { if (e.velocity > 0) --recDrums; });
        }
        check (drumOns == (int) pc.drums.size() && wrongPitch == 0, "drums: every hit plays once on MIDI channel 10, untransposed, unchorded");
        check (recDrums == 0, "drums: never recorded");

        // bake + export
        auto baked = OfflineRenderer::bake (pc, ArpPlayer::Settings(), 2);
        check (baked.drums.size() == 2 * pc.drums.size(), "bake: drums stay a separate track (once per pass)");
        auto up = baked; Transforms::transposeForExport (up, 4, 1);
        check (up.drums == baked.drums, "export key / octave leave the drums alone");
        auto ch = Transforms::chain ({ pc, pc }, { 1, 1 });
        check (ch.drums.size() == 2 * pc.drums.size(), "pattern chain carries the drums");
        auto back = Clip::fromValueTree (pc.toValueTree());
        check (back.drums == pc.drums, "clip state keeps the drum track");
        pc.name = "Moonlit Glade"; pc.section = (int) Generator::SectionVerse;
        pc.bass = Generator::makeBass (pc);
        auto dir = juce::File::getSpecialLocation (juce::File::tempDirectory).getChildFile ("bard-drums-test");
        dir.deleteRecursively(); dir.createDirectory();
        auto f = dir.getChildFile (ClipIO::exportBaseName (pc) + ".mid");
        auto files = ClipIO::writeMidiWithBass (pc, f);
        check (files.size() == 3 && files[2].getFileName() == ClipIO::exportBaseName (pc) + " Drums.mid", "MIDI export: melody + \"... Bass.mid\" + \"... Drums.mid\"");
        int n10 = 0, other = 0;
        {
            juce::FileInputStream in (files[juce::jmin (2, files.size() - 1)]);
            juce::MidiFile mf;
            if (in.openedOk() && mf.readFrom (in))
                for (auto* ev : *mf.getTrack (0)) if (ev->message.isNoteOn()) (ev->message.getChannel() == 10 ? n10 : other)++;
        }
        check (n10 == (int) pc.drums.size() && other == 0, "drums MIDI file: every hit, on channel 10");
        dir.deleteRecursively();

        // the drum kit sounds
        Clip only = pc; only.notes.clear(); only.bass.clear();
        auto sp = defaultsOf (SynthParams::descriptors());
        auto audio = OfflineRenderer::renderDry (only, sp, 44100.0, 2.0);
        const float peak = audio.getMagnitude (0, audio.getNumSamples());
        bool finite = true;
        for (int i = 0; i < audio.getNumSamples(); i += 7) finite &= std::isfinite (audio.getSample (0, i));
        check (peak > 0.01f && finite, "drum kit renders audible, finite sound (also without melody)");
        Clip melodyOnly = pc; melodyOnly.drums.clear(); melodyOnly.notes.clear(); melodyOnly.bass.clear();
        melodyOnly.notes = { { 40, 0.0, 1.0, 0.9f } };
        Clip asDrumCh = melodyOnly; asDrumCh.notes.clear();
        auto silent = OfflineRenderer::renderDry (asDrumCh, sp, 44100.0, 1.0);
        check (silent.getMagnitude (0, silent.getNumSamples()) < 1.0e-4f, "no drums, no notes: silence");
    }

    // ---- inversions
    {
        Clip c; c.key = 0; c.scaleIndex = 0; c.bpm = 100; c.lengthBeats = 16; c.progression = { 0, 3, 4, 5 };   // C F G Am
        c.notes = { { 60, 0.0, 0.5, 0.8f }, { 64, 0.5, 0.5, 0.6f }, { 67, 1.0, 0.5, 0.7f }, { 62, 1.5, 0.25, 0.5f },
                    { 72, 2.0, 1.0, 0.9f }, { 67, 3.0, 0.5, 0.6f },
                    { 50, 4.0, 1.0, 0.5f }, { 55, 9.0, 1.0, 0.5f } };   // other bars: replaced
        auto pcIn = [] (int p, std::initializer_list<int> pcs) { for (auto x : pcs) if (p % 12 == x) return true; return false; };
        const std::vector<std::vector<int>> triads { { 0, 4, 7 }, { 5, 9, 0 }, { 7, 11, 2 }, { 9, 0, 4 } };
        const auto bar1 = std::vector<Note> (c.notes.begin(), c.notes.begin() + 6);
        juce::Random rng (11);
        auto x = c;
        auto inv = Transforms::inversions (x, rng);
        bool kinds = inv.size() == 4 && inv[0] == -1, differ = true;
        for (size_t b = 1; b < inv.size(); ++b) { kinds &= inv[b] >= 0 && inv[b] <= 2; differ &= inv[b] != (b == 1 ? 0 : inv[b - 1]); }
        check (kinds && differ, "inversions: a random inversion for bars 2-4, never the same twice in a row");
        check (std::vector<Note> (x.notes.begin(), x.notes.begin() + 6) == bar1, "inversions: bar 1 stays exactly as it is");
        bool rhythm = x.notes.size() == 24, chordTones = true;
        for (int b = 1; b < 4 && rhythm; ++b)
            for (int i = 0; i < 6; ++i)
            {
                const auto& n = x.notes[(size_t) (b * 6 + i)];
                rhythm &= std::abs (n.start - (bar1[(size_t) i].start + b * 4.0)) < 1.0e-9 && n.length == bar1[(size_t) i].length
                          && n.velocity == bar1[(size_t) i].velocity;
                if (i != 3) { const auto& t = triads[(size_t) b]; chordTones &= pcIn (n.pitch, { t[0], t[1], t[2] }); }
            }
        check (rhythm, "inversions: every bar plays bar 1's rhythm, lengths and velocities");
        check (chordTones, "inversions: bar 1's chord tones land on the chord tones of each bar's chord");
        auto lowestChordTone = [&] (int bar, int k)
        {
            auto f = Transforms::invertedFigure (c, bar, k);
            int lo = 127;
            for (size_t i = 0; i < f.size(); ++i) if (i != 3) lo = juce::jmin (lo, f[i].pitch);
            return lo % 12;
        };
        check (lowestChordTone (1, 0) == 5 && lowestChordTone (1, 1) == 9 && lowestChordTone (1, 2) == 0,
               "inversions: root position / 1st / 2nd put the root / third / fifth lowest (F major: F, A, C)");
        auto f0 = Transforms::invertedFigure (c, 1, 0), f2 = Transforms::invertedFigure (c, 1, 2);
        double m0 = 0, m2 = 0, m1 = 0;
        for (auto& n : f0) m0 += n.pitch;
        for (auto& n : f2) m2 += n.pitch;
        for (auto& n : bar1) m1 += n.pitch;
        check (std::abs (m0 - m1) / 6.0 <= 6.0 && std::abs (m2 - m1) / 6.0 <= 6.0, "inversions: stay in bar 1's register");
        std::set<std::vector<int>> seen;
        for (int sd = 1; sd <= 12; ++sd) { juce::Random r2 (sd); auto y = c; seen.insert (Transforms::inversions (y, r2)); }
        check (seen.size() >= 3, "inversions: random, different on every click");
        auto one = c;
        juce::Random r3 (5);
        auto invOne = Transforms::inversions (one, r3, 2);
        bool onlyThird = invOne[0] == -1 && invOne[1] == -1 && invOne[2] >= 0 && invOne[3] == -1;
        for (auto& n : one.notes) if (n.start < 8.0 || n.start >= 12.0) onlyThird &= std::find (c.notes.begin(), c.notes.end(), n) != c.notes.end();
        check (onlyThird, "inversions with bar 3 selected: only bar 3 changes");
        auto first = c;
        juce::Random r4 (6);
        auto invFirst = Transforms::inversions (first, r4, 0);
        bool firstInv = invFirst[0] == 1 || invFirst[0] == 2;
        bool changed = false;
        for (int i = 0; i < 6; ++i) changed |= first.notes[(size_t) i].pitch != bar1[(size_t) i].pitch;
        check (firstInv && changed, "inversions with bar 1 selected: bar 1 gets a 1st or 2nd inversion of its own chord");
        Clip pent = c; pent.scaleIndex = 0;
        for (int i = 0; i < (int) Theory::scales().size(); ++i) if (Theory::scales()[(size_t) i].steps.size() == 5) { pent.scaleIndex = i; break; }
        for (auto& n : pent.notes) n.pitch = Theory::snapToScale (n.pitch, pent.key, pent.scale());
        juce::Random r5 (8);
        Transforms::inversions (pent, r5);
        bool inScale = true;
        for (auto& n : pent.notes) inScale &= Theory::isInScale (n.pitch, pent.key, pent.scale());
        check (inScale && pent.scale().steps.size() == 5, "inversions: stay in a pentatonic scale too");
        Clip empty = c; empty.notes.erase (empty.notes.begin(), empty.notes.begin() + 6);
        juce::Random r6 (1);
        auto none = Transforms::inversions (empty, r6);
        check (std::all_of (none.begin(), none.end(), [] (int k) { return k < 0; }), "inversions: empty bar 1 changes nothing");
    }

    // ---- Theme (moods), Groove, Phrase and the hosted-VST3 random preset
    {
        using namespace ExtraModes;
        check (genModeFromInt (3) == GenMode::Groove && genModeFromInt (7) == GenMode::Arp && genModeFromInt (-1) == GenMode::Arp,
               "modes: stored mode numbers load (unknown ones fall back to Arpeggio)");
        check (Generator::modeNames().size() == numGenModes && Generator::stylesFor (GenMode::Theme) == moodNames()
                   && Generator::stylesFor (GenMode::Groove).size() == (int) grooves().size()
                   && Generator::stylesFor (GenMode::Phrase).size() == (int) phraseStyles().size(),
               "modes: Arpeggio, Motif, Theme, Groove, Phrase; Theme's styles are the moods");
        juce::Random dr (5);
        std::set<int> seen;
        for (int i = 0; i < 600; ++i) seen.insert ((int) Generator::randomMode (dr));
        check (seen.size() == (size_t) numGenModes, "dice: picks every one of the five modes");

        Clip base;
        base.key = 2; base.scaleIndex = 1; base.bpm = 100; base.progression = { 0, 5, 3, 4 };
        bool allOk = true, det = true;
        for (auto m : { GenMode::Theme, GenMode::Groove, GenMode::Phrase })
            for (int s = 0; s < Generator::stylesFor (m).size(); ++s)
                for (int bars : { 1, 2, 4, 8 })
                    for (juce::int64 seed : { 3, 77 })
                    {
                        GenParams g; g.mode = m; g.style = s; g.lengthBars = bars; g.seed = seed; g.density = 0.6f; g.range = 0.5f;
                        auto c = Generator::generate (base, g);
                        auto c2 = Generator::generate (base, g);
                        det &= c.notes == c2.notes;
                        bool ok = ! c.notes.empty() && c.mode == m;
                        for (auto& n : c.notes) ok &= n.start >= -1.0e-9 && n.end() <= c.lengthBeats + 1.0e-6 && n.pitch >= 12 && n.pitch <= 120 && n.length > 0;
                        if (! ok) std::cout << "        " << Generator::modeShortName (m) << " / " << Generator::stylesFor (m)[s] << " / " << bars << " bars failed\n";
                        allOk &= ok;
                    }
        check (allOk, "Theme / Groove / Phrase: every style writes notes inside the clip at 1, 2, 4 and 8 bars");
        check (det, "Theme / Groove / Phrase: deterministic for a seed");

        bool ctxOk = true;
        juce::Random mr (11);
        for (int m = 0; m < (int) moods().size(); ++m)
            for (int i = 0; i < 20; ++i)
            {
                auto x = moodContext (m, mr);
                bool scaleOk = false;
                for (auto* s : moods()[(size_t) m].scales) scaleOk |= juce::String (Theory::scales()[(size_t) x.scaleIndex].name) == s;
                ctxOk &= scaleOk && x.bpm >= moods()[(size_t) m].bpmLo && x.bpm <= moods()[(size_t) m].bpmHi
                         && ! Theory::parseProgression (x.progression).empty();
            }
        check (ctxOk, "moods: each suggests one of its own scales, a tempo in its range and a progression");
        bool consonant = true;
        for (int m = 0; m < (int) moods().size(); ++m)
            for (int i = 0; i < 40; ++i)
            {
                auto x = moodContext (m, mr);
                const auto& sc = Theory::scales()[(size_t) x.scaleIndex];
                if (fifthAbove (sc, 0)) consonant &= progressionIsConsonant (sc, x.progression);
            }
        check (consonant, "moods: the suggested progression has no diminished chords in the suggested scale");
        {
            Clip t = base; t.mode = GenMode::Theme; t.style = (int) moods().size() - 1; t.name = "Hollow";
            check (ClipIO::exportBaseName (t).endsWith (juce::String ("bpm") + (false ? "" : " Verse") + " " + moodNames()[t.style] + " - Hollow"),
                   "export name: a Theme carries its mood after the song type");
        }

        // moods without chromatic colour stay in the scale
        bool inScale = true;
        int tested = 0;
        for (int m = 0; m < (int) moods().size(); ++m)
        {
            const auto& f = moods()[(size_t) m];
            if (f.chromatic > 0 || f.tritone > 0 || f.accomp == LowCluster || f.accomp == TritoneDrone) continue;
            ++tested;
            for (juce::int64 seed = 1; seed < 6; ++seed)
            {
                GenParams g; g.mode = GenMode::Theme; g.style = m; g.lengthBars = 4; g.seed = seed;
                auto c = Generator::generate (base, g);
                for (auto& n : c.notes) inScale &= Theory::isInScale (n.pitch, c.key, c.scale());
            }
        }
        check (tested > 0 && inScale, "Theme: moods without chromatic colour stay in the scale");

        // moods sound different: the brightest mood vs the darkest (average pitch, loudness, busyness)
        auto stats = [&base] (int mood)
        {
            double pitch = 0, vel = 0; int n = 0;
            for (juce::int64 seed = 1; seed <= 12; ++seed)
            {
                GenParams g; g.mode = GenMode::Theme; g.style = mood; g.lengthBars = 4; g.seed = seed; g.density = 0.6f;
                for (auto& x : Generator::generate (base, g).notes) { pitch += x.pitch; vel += x.velocity; ++n; }
            }
            return std::array<double, 3> { pitch / juce::jmax (1, n), vel / juce::jmax (1, n), (double) n };
        };
        const int hi = moodNames().indexOf ("Happy") >= 0 ? moodNames().indexOf ("Happy") : moodNames().indexOf ("Battle");
        const int lo = moodNames().indexOf ("Sad") >= 0 ? moodNames().indexOf ("Sad") : moodNames().indexOf ("Respite");
        const auto a1 = stats (hi), a2 = stats (lo);
        const bool byPitch = moodNames().contains ("Happy");   // Battle sits low on its ostinato: louder and busier, not higher
        check ((! byPitch || a1[0] > a2[0]) && a1[1] > a2[1] && a1[2] > a2[2],
               (juce::String ("Theme: ") + moodNames()[hi] + (byPitch ? " is higher, louder and busier than " : " is louder and busier than ")
                + moodNames()[lo]).toRawUTF8());

        // a groove repeats bar after bar on its chord roots (density 1 keeps every hit)
        bool periodic = true, onRoot = true;
        for (int s = 0; s < (int) grooves().size(); ++s)
        {
            GenParams g; g.mode = GenMode::Groove; g.style = s; g.lengthBars = 4; g.seed = 9; g.density = 1.0f; g.range = 0.2f;
            Clip same = base; same.progression = { 0 };
            auto c = Generator::generate (same, g);
            const double bpb = c.beatsPerBar();
            std::vector<std::pair<double, int>> b0, b1;
            for (auto& n : c.notes)
            {
                if (n.start < bpb - 1.0e-9) b0.push_back ({ n.start, n.pitch });
                else if (n.start < 2 * bpb - 1.0e-9) b1.push_back ({ n.start - bpb, n.pitch });
            }
            std::sort (b0.begin(), b0.end()); std::sort (b1.begin(), b1.end());
            periodic &= b0 == b1 && ! b0.empty();
            auto c2 = Generator::generate (base, g);
            for (int bar = 0; bar < c2.numBars(); ++bar)
            {
                int first = -1;
                for (auto& n : c2.notes) if (std::abs (n.start - bar * bpb) < 1.0e-6) { first = n.pitch; break; }
                const int rootPc = (c2.key + c2.scale().steps[(size_t) (c2.progression[(size_t) bar % c2.progression.size()] % (int) c2.scale().steps.size())]) % 12;
                onRoot &= first >= 0 && (first % 12) == rootPc;
            }
        }
        check (periodic, "Groove: the riff repeats bar after bar");
        check (onRoot, "Groove: every bar starts on its chord's root");

        // a phrase ends on a held chord tone (a cadence)
        bool cadence = true;
        for (int s = 0; s < (int) phraseStyles().size(); ++s)
        {
            const auto acc = phraseStyles()[(size_t) s].feel.accomp;
            if (acc != NoAccomp && acc != Pad && acc != OpenFifth) continue;
            for (juce::int64 seed = 1; seed < 5; ++seed)
            {
                GenParams g; g.mode = GenMode::Phrase; g.style = s; g.lengthBars = 4; g.seed = seed; g.density = 0.5f;
                auto c = Generator::generate (base, g);
                const Note* last = nullptr;
                for (auto& n : c.notes) if (last == nullptr || n.start > last->start + 1.0e-9 || (std::abs (n.start - last->start) < 1.0e-9 && n.pitch > last->pitch)) last = &n;
                const auto chord = Theory::diatonicChord (c.scale(), c.degreeAtBeat (last->start + 1.0e-4), false);
                bool tone = false;
                for (auto iv : chord) tone |= ((c.rootMidi() + iv) % 12 + 12) % 12 == last->pitch % 12;
                cadence &= tone && last->length >= 0.5;
            }
        }
        check (cadence, "Phrase: ends on a held chord tone (a cadence)");

        // random preset: folders and picking
        auto root = juce::File::getSpecialLocation (juce::File::tempDirectory).getChildFile ("vst3-presets-selftest");
        root.deleteRecursively();
        for (auto* p : { "Vendor Inc/My Synth/Bank A/a.vstpreset", "Vendor Inc/My Synth/b.vstpreset", "Other Co/My Synth/c.vstpreset",
                         "Vendor Inc/Other Synth/d.vstpreset", "Vendor Inc/My Synth/readme.txt" })
        {
            auto f = root.getChildFile (p);
            f.getParentDirectory().createDirectory();
            f.replaceWithText ("x");
        }
        auto names = [] (const juce::Array<juce::File>& fs) { juce::StringArray s; for (auto& f : fs) s.add (f.getFileName()); s.sort (true); return s.joinIntoString (","); };
        check (names (HostedPresets::find ("Vendor Inc", "My Synth", { root })) == "a.vstpreset,b.vstpreset",
               "random preset: finds <vendor>/<plugin> .vstpreset files (sub-folders too, nothing else)");
        check (names (HostedPresets::find ("Somebody", "my-synth", { root })) == "a.vstpreset,b.vstpreset,c.vstpreset",
               "random preset: plugin folder matched loosely when the vendor folder differs");
        check (HostedPresets::find ("Vendor Inc", "Missing", { root }).isEmpty(), "random preset: no folder, no presets");
        root.deleteRecursively();
        juce::Random pr (3);
        std::set<int> got;
        bool never = true;
        for (int i = 0; i < 300; ++i) { const int k = HostedPresets::pickOther (5, 2, pr); never &= k != 2 && k >= 0 && k < 5; got.insert (k); }
        check (never && got.size() == 4 && HostedPresets::pickOther (1, 0, pr) == 0 && HostedPresets::pickOther (0, 0, pr) == -1,
               "random preset: always a different program, every other one reachable");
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
              << Generator::modeShortName (gp.mode) << " / " << Generator::stylesFor (gp.mode)[gp.style]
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
    }
    if (forge.size() == 3) ++num;

    // ---- 3.3: battle drums on every saga (with bass), and a bar-select variation
    struct DrumDemo
    {
        const char* title; int saga; int section; juce::int64 seed; int barVar; const char* mixer; const char* feature;
        // 3.5: another mode (Theme mood / Groove / Phrase) and instrument than the saga's
        GenMode mode = GenMode::Arp; const char* style = nullptr; const char* preset = nullptr; int key = -1;
    };
    const std::vector<DrumDemo> drumDemos {
        { "Forge March + drums: Chorus",      0, Generator::SectionChorus,    1301, -1, "Battle Master", "Drums: war march (gran cassa + tenor drum on 3+3+2+2+2, snare pick-ups, anvil) + Chorus snares and cymbals, + Bass" },
        { "Wheel of Toil + drums: Verse",     1, Generator::SectionVerse,     1302, -1, "Battle Master", "Drums: driving anvil ostinato over gran cassa, + Bass" },
        { "Riders of Wrath + drums: Intro",   2, Generator::SectionIntro,     1303, -1, "Thunder Hall",  "Drums: slow doom (gran cassa, tam-tam, low toms), Intro crescendo, + Bass" },
        { "Steel Fanfare + drums: Build-Up",  3, Generator::SectionBuildUp,   1304, -1, "Battle Master", "Drums: Build-Up snare roll, denser and louder to the cymbal, + Bass" },
        { "Tender Oath + drums: Verse",       4, Generator::SectionVerse,     1305, -1, "Thunder Hall",  "Drums: very soft, sparse low tom, + Bass" },
        { "Funeral Pyre + drums: Ending",     5, Generator::SectionEnding,    1306, -1, "Thunder Hall",  "Drums: funeral toll, closing on one huge gran cassa + cymbal + tam-tam hit, + Bass" },
        { "Hyborian Battle + drums: Climax",  6, Generator::SectionClimax,    1307, -1, "Battle Master", "Drums: taiko toms on the melody, accented snares, Climax everything, + Bass" },
        { "Bar select: bar 3 re-rolled",      0, Generator::SectionVerse,     1308,  2, "Battle Master", "Bar select: the Forge March Verse with only bar 3 re-generated by the dice (melody, bass and drums); bars 1, 2, 4 unchanged" },
        { "Inversion button",                 3, Generator::SectionVerse,     1309, -2, "Battle Master", "Inversion: the Steel Fanfare Verse as generated, then after the Inversion button (bar 1's figure on every chord in random inversions), + Bass + Drums" },
        // ---- 3.5: Theme moods, a Groove and a Phrase
        { "Theme: Battle",                    3, Generator::SectionVerse,     1501, -1, "Battle Master", "Theme mode, mood Battle: a fanfare theme climbing in fourths and fifths on dotted martial rhythms over a driving ostinato, + Bass + Drums",
          GenMode::Theme, "Battle", "Steel & Thunder", 4 },
        { "Theme: Respite",                   4, Generator::SectionVerse,     1502, -1, "Thunder Hall",  "Theme mode, mood Respite: a campfire rest, slow, legato and stepwise over a warm chord, + Bass + Drums",
          GenMode::Theme, "Respite", "Oboe & Strings", 2 },
        { "Theme: Noble",                     3, Generator::SectionVerse,     1503, -1, "Thunder Hall",  "Theme mode, mood Noble: stately long notes and dotted steps arching upward over horn fifths, + Bass + Drums",
          GenMode::Theme, "Noble", "Horn Section", 7 },
        { "Groove: Gallop Groove",            1, Generator::SectionVerse,     1504, -1, "Battle Master", "Groove mode: the cavalry gallop riff on each chord's root with a fill into bar 4, + Bass + Drums",
          GenMode::Groove, "Gallop Groove", "Low Strings Ostinato", 9 },
        { "Phrase: Herald's Call",            3, Generator::SectionVerse,     1505, -1, "Battle Master", "Phrase mode: herald lines that climb to the fifth, the last one to the octave, + Bass + Drums",
          GenMode::Phrase, "Herald's Call", "Steel Trumpets", 7 },
    };
    for (auto& d : drumDemos)
    {
        const auto& sd = Generator::sagaDefaults (d.saga);
        Clip ctx;
        Generator::applySaga (ctx, d.saga);
        GenParams gp;
        gp.mode = sd.mode; gp.style = sd.style; gp.density = sd.density; gp.range = 0.4f; gp.lengthBars = 4; gp.seed = d.seed; gp.section = d.section;
        if (d.style != nullptr)
        {
            gp.mode = d.mode;
            gp.style = juce::jmax (0, Generator::stylesFor (d.mode).indexOf (d.style));
            gp.density = 0.6f;
            if (d.key >= 0) ctx.key = d.key;
            if (d.mode == GenMode::Theme)
            {
                juce::Random r (d.seed);
                const auto mc = ExtraModes::moodContext (gp.style, r);
                ctx.scaleIndex = mc.scaleIndex;
                ctx.bpm = mc.bpm;
                ctx.progression = Generator::sectionProgression (Theory::parseProgression (mc.progression), ctx.section);
            }
        }
        auto clip = Generator::generate (ctx, gp);
        if (d.section != Generator::SectionEnding) Generator::applyLoopEnd (clip, 0.125 * clip.beatsPerBar());
        clip.bass = Generator::makeBass (clip);
        clip.drums = Generator::makeDrums (clip, d.seed);
        int passes = 1;
        if (d.barVar == -2)
        {
            // the clip, then the clip after the Inversion button
            auto inv = clip;
            juce::Random r (d.seed + 7);
            Transforms::inversions (inv, r);
            inv.bass = Generator::makeBass (inv);
            inv.drums = Generator::makeDrums (inv, d.seed);
            const auto nm = clip.name;
            clip = Transforms::chain ({ clip, inv }, { 1, 1 });
            clip.name = nm + " (inversions)";
            clip.section = d.section;
        }
        if (d.barVar >= 0)
        {
            // the same clip twice: as generated, then with one bar re-rolled (as the dice do with a bar selected)
            gp.seed = d.seed + 1000;
            auto other = Generator::generate (clip, gp);
            Generator::applyLoopEnd (other, 0.125 * other.beatsPerBar());
            other.bass = Generator::makeBass (other);
            other.drums = Generator::makeDrums (other, gp.seed);
            auto varied = Transforms::mergeBar (clip, other, d.barVar);
            clip = Transforms::chain ({ clip, varied }, { 1, 1 });
            clip.name = varied.name;
            clip.section = d.section;
        }
        auto baked = OfflineRenderer::bake (clip, ArpPlayer::Settings(), passes);

        auto sp = defaultsOf (SynthParams::descriptors());
        const char* presetUsed = d.preset != nullptr ? d.preset : sd.preset;
        applyValues (sp, SynthParams::descriptors(), presetByName (presetUsed).values);
        const auto& rp = presetByName (presetUsed);
        auto fp = defaultsOf (FxParams::descriptors());
        const auto& eq = FxChain::eqPresets()[(size_t) FxChain::eqPresetForCategory (rp.category)];
        fp.eqLowCut = eq.lowCut; fp.eqLowGain = eq.lowGain; fp.eqMidFreq = eq.midFreq; fp.eqMidGain = eq.midGain;
        fp.eqMidQ = eq.midQ; fp.eqHighGain = eq.highGain; fp.eqHighCut = eq.highCut;
        FxChain::applyMixerPreset (fp, mixerByName (d.mixer));
        const double sr = 44100.0;
        std::vector<juce::AudioBuffer<float>> parts { OfflineRenderer::renderDry (baked, sp, sr, 5.0) };
        auto audio = OfflineRenderer::mixAndMaster (parts, { 0.0f }, fp, clip.bpm, sr, true);
        capPeak (audio, -2.0f);

        const auto base = ClipIO::exportBaseName (baked);
        const auto fileName = juce::String (num).paddedLeft ('0', 2) + "-" + slug (base) + ".mp3";
        auto f = outDir.getChildFile (fileName);
        const bool ok = OfflineRenderer::writeAudioFile (audio, sr, f);
        auto midiFiles = ClipIO::writeMidiWithBass (baked, f.withFileExtension ("mid"));   // melody + Bass + Drums
        for (auto& mf : midiFiles)   // release assets: no spaces in the file names ("-Bass.mid", "-Drums.mid")
        {
            auto renamed = mf.getSiblingFile (mf.getFileName().replace (" ", "-"));
            if (renamed != mf && mf.moveFileTo (renamed)) mf = renamed;
        }
        std::cout << (ok ? "wrote " : "FAILED ") << f.getFullPathName() << "  (" << baked.notes.size() << " notes, "
                  << baked.drums.size() << " drum hits, \"" << clip.name << "\", " << audio.getNumSamples() / sr << " s)\n";
        index << "| " << num << " | **" << clip.name << "** | [" << d.title << "](docs/audio/" << fileName << ")";
        for (auto& mf : midiFiles)
            index << " · [" << (mf.getFileName().endsWith ("-Drums.mid") ? "Drums MIDI" : mf.getFileName().endsWith ("-Bass.mid") ? "Bass MIDI" : "MIDI")
                  << "](docs/audio/" << mf.getFileName() << ")";
        index << " | " << Generator::sectionNames()[d.section] << " | " << presetUsed << " | "
              << Generator::modeShortName (gp.mode) << " / " << Generator::stylesFor (gp.mode)[gp.style]
              << " | " << Theory::keyNames()[clip.key] << " " << Theory::scales()[(size_t) clip.scaleIndex].name << ", " << Theory::timeSigName (clip.sig)
              << " | " << (int) clip.bpm << " | " << d.feature << " |\n";
        ++num;
    }
    outDir.getChildFile ("index.md").replaceWithText (index);
    std::cout << index;
    return 0;
}
