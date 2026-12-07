#include "OfflineRenderer.h"
#include "Orchestrator.h"
#include "Mp3Writer.h"
#include <juce_audio_formats/juce_audio_formats.h>

namespace arp::OfflineRenderer
{
juce::AudioBuffer<float> render (const Clip& clip, const SynthParams& sp, const FxParams& fp, const RenderOptions& o)
{
    constexpr int block = 512;
    const double sr = o.sampleRate;
    const double clipSeconds = clip.lengthBeats * 60.0 / juce::jmax (1.0, clip.bpm) / juce::jmax (0.0625, o.speed);
    const int total = (int) ((clipSeconds * juce::jmax (1, o.passes) + o.tailSeconds) * sr);

    HybridSynth synth;
    synth.prepare (sr, block);
    synth.setParams (sp);
    PartsSynth parts;
    parts.prepare (sr, block);
    voiceParts (parts, sp);
    FxChain fx;
    fx.prepare (sr, block);
    ArpPlayer player;
    player.prepare (sr);
    player.setClip (std::make_shared<Clip> (clip));

    juce::AudioBuffer<float> out (2, total);
    out.clear();
    juce::AudioBuffer<float> tmp (2, block);
    juce::MidiBuffer midi;

    ArpPlayer::Settings st;
    st.loop = o.passes > 1;
    st.speed = o.speed;
    st.transportPlaying = true;
    st.chordMode = o.chordType >= 0;
    st.chordType = juce::jmax (0, o.chordType);
    st.octave = o.octave;
    st.strumType = o.strumType;
    st.strumMs = o.strumMs;
    st.strumVary = o.strumVary;
    std::vector<int> keys = o.heldKeys;
    if (keys.empty() && st.chordMode) keys.push_back (clip.rootMidi());

    const int playSamples = (int) (clipSeconds * juce::jmax (1, o.passes) * sr);
    bool keyDown = false;
    for (int pos = 0; pos < total; pos += block)
    {
        const int n = juce::jmin (block, total - pos);
        midi.clear();
        if (! keys.empty())
        {
            if (! keyDown && pos == 0) { for (auto k : keys) midi.addEvent (juce::MidiMessage::noteOn (1, k, 0.9f), 0); keyDown = true; }
            if (keyDown && pos + n >= playSamples)
            {
                for (auto k : keys) midi.addEvent (juce::MidiMessage::noteOff (1, k), juce::jmax (0, playSamples - pos - 1));
                keyDown = false;
            }
        }
        if (pos >= playSamples) st.transportPlaying = false;
        player.process (midi, n, clip.bpm, st);
        tmp.setSize (2, n, false, false, true);
        tmp.clear();
        synth.renderNextBlock (tmp, midi, 0, n);
        if (clip.hasParts()) parts.renderNextBlock (tmp, player.getPartsMidi(), 0, n);
        fx.process (tmp, fp, clip.bpm, o.fxEnabled);
        for (int c = 0; c < 2; ++c) out.copyFrom (c, pos, tmp, c, 0, n);
    }
    return out;
}

static Clip bakeMelody (const Clip& clip, ArpPlayer::Settings st, int passes, double sr);

Clip bake (const Clip& clip, ArpPlayer::Settings st, int passes, double sr)
{
    // The melody is baked with every performance setting; the bass is baked on its own as written
    // (no chord, no strum) so it stays a separate track.
    Clip melody = clip;
    melody.bass.clear();
    for (auto& part : melody.parts) part.clear();
    Clip out = bakeMelody (melody, st, passes, sr);
    // orchestral parts: repeated and scaled to real beats as written, moved with the octave setting
    for (int s = 0; s < NumOrchSections; ++s)
    {
        out.parts[(size_t) s] = Orchestrator::bake (clip.parts[(size_t) s], clip.lengthBeats, passes, st.speed);
        if (st.octave != 0) Orchestrator::transpose (out.parts[(size_t) s], juce::jlimit (-3, 3, st.octave) * 12);
    }
    if (! clip.bass.empty())
    {
        Clip b = clip;
        b.notes = clip.bass;
        b.bass.clear();
        auto bs = st;
        bs.chordMode = false;
        bs.strumType = 0;
        bs.strumMs = 0.0;
        bs.strumVary = 0.0f;
        out.bass = bakeMelody (b, bs, passes, sr).notes;
        out.sortNotes();
    }
    return out;
}

static Clip bakeMelody (const Clip& clip, ArpPlayer::Settings st, int passes, double sr)
{
    constexpr int block = 512;
    Clip out = clip;
    out.notes.clear();
    const double speed = juce::jlimit (0.0625, 8.0, st.speed);
    const double passBeats = clip.lengthBeats / speed;          // real beats per pass
    passes = juce::jmax (1, passes);
    out.lengthBeats = passBeats * passes;
    if (clip.notes.empty() || clip.lengthBeats <= 0) return out;

    ArpPlayer p;
    p.prepare (sr);
    p.setClip (std::make_shared<Clip> (clip));
    st.transportPlaying = true;
    st.recording = true;
    st.loop = false;
    const double samplesPerBeat = 60.0 / juce::jmax (1.0, clip.bpm) * sr;
    // one pass, then a tail so pending strum notes and note-offs come out naturally
    const int total = (int) (passBeats * samplesPerBeat + juce::jmax (2.5, st.strumMs * 0.001 + 0.5) * sr);
    juce::MidiBuffer m;
    std::vector<RecEvent> ev;
    for (int pos = 0; pos < total; pos += block)
    {
        m.clear();
        p.process (m, juce::jmin (block, total - pos), clip.bpm, st);
        p.recordFifo.drain ([&ev] (const RecEvent& e) { ev.push_back (e); });
    }
    std::array<int, 128> open; open.fill (-1);
    std::vector<Note> one;
    for (auto& e : ev)
    {
        if (e.pitch < 0 || e.pitch > 127) continue;
        auto& o = open[(size_t) e.pitch];
        if (o >= 0) { one[(size_t) o].length = juce::jmax (1.0 / 64.0, e.beat - one[(size_t) o].start); o = -1; }
        if (e.velocity > 0)
        {
            Note n;
            n.pitch = e.pitch;
            n.start = e.beat;
            n.velocity = e.velocity;
            n.length = 0.25;
            o = (int) one.size();
            one.push_back (n);
        }
    }
    for (int pass = 0; pass < passes; ++pass)
        for (auto n : one)
        {
            n.start += pass * passBeats;
            out.notes.push_back (n);
        }
    out.sortNotes();
    out.bpm = clip.bpm;
    return out;
}

juce::AudioBuffer<float> renderDry (const Clip& baked, const SynthParams& sp, double sr, double tail)
{
    constexpr int block = 512;
    double lastBeat = baked.lengthBeats;
    for (auto& n : baked.notes) lastBeat = juce::jmax (lastBeat, n.start + n.playedLength());
    const int total = (int) ((lastBeat * 60.0 / juce::jmax (1.0, baked.bpm) + tail) * sr);
    HybridSynth synth;
    synth.prepare (sr, block);
    synth.setParams (sp);
    ArpPlayer player;
    player.prepare (sr);
    auto c = baked;
    c.lengthBeats = lastBeat + 1.0;
    for (auto& part : c.parts) part.clear();
    player.setClip (std::make_shared<Clip> (c));
    ArpPlayer::Settings st;
    st.transportPlaying = true;
    st.loop = false;
    juce::AudioBuffer<float> out (2, total), tmp (2, block);
    out.clear();
    juce::MidiBuffer midi;
    for (int pos = 0; pos < total; pos += block)
    {
        const int n = juce::jmin (block, total - pos);
        midi.clear();
        player.process (midi, n, baked.bpm, st);
        tmp.setSize (2, n, false, false, true);
        tmp.clear();
        synth.renderNextBlock (tmp, midi, 0, n);
        for (int ch = 0; ch < 2; ++ch) out.copyFrom (ch, pos, tmp, ch, 0, n);
    }
    return out;
}

void voiceParts (PartsSynth& ps, const SynthParams& sp)
{
    // the parts sit in the same hall as the melody, at a level that holds their own against it
    ps.setVoicing ((int) std::round (sp.hall), sp.hallSize, sp.hallMix, sp.level + 3.0f);
}

juce::AudioBuffer<float> renderPartsDry (const Clip& baked, const SynthParams& sp, double sr, double tail)
{
    if (! baked.hasParts()) return {};
    constexpr int block = 512;
    double lastBeat = baked.lengthBeats;
    for (auto& part : baked.parts)
        for (auto& n : part.notes) lastBeat = juce::jmax (lastBeat, n.start + n.length);
    const int total = (int) ((lastBeat * 60.0 / juce::jmax (1.0, baked.bpm) + tail) * sr);
    PartsSynth synth;
    synth.prepare (sr, block);
    voiceParts (synth, sp);
    ArpPlayer player;
    player.prepare (sr);
    auto c = baked;
    c.lengthBeats = lastBeat + 1.0;
    c.notes.clear();
    c.bass.clear();
    player.setClip (std::make_shared<Clip> (c));
    ArpPlayer::Settings st;
    st.transportPlaying = true;
    st.loop = false;
    juce::AudioBuffer<float> out (2, total), tmp (2, block);
    out.clear();
    juce::MidiBuffer midi;
    for (int pos = 0; pos < total; pos += block)
    {
        const int n = juce::jmin (block, total - pos);
        midi.clear();
        player.process (midi, n, baked.bpm, st);
        tmp.setSize (2, n, false, false, true);
        tmp.clear();
        synth.renderNextBlock (tmp, player.getPartsMidi(), 0, n);
        for (int ch = 0; ch < 2; ++ch) out.copyFrom (ch, pos, tmp, ch, 0, n);
    }
    return out;
}

juce::AudioBuffer<float> mixAndMaster (const std::vector<juce::AudioBuffer<float>>& parts, const std::vector<float>& gainsDb,
                                       const FxParams& fp, double bpm, double sr, bool fxEnabled)
{
    constexpr int block = 512;
    int total = 0;
    for (auto& p : parts) total = juce::jmax (total, p.getNumSamples());
    juce::AudioBuffer<float> mix (2, juce::jmax (1, total));
    mix.clear();
    for (size_t i = 0; i < parts.size(); ++i)
    {
        const float g = juce::Decibels::decibelsToGain (i < gainsDb.size() ? gainsDb[i] : 0.0f);
        for (int ch = 0; ch < 2; ++ch)
            mix.addFrom (ch, 0, parts[i], juce::jmin (ch, parts[i].getNumChannels() - 1), 0, parts[i].getNumSamples(), g);
    }
    FxChain fx;
    fx.prepare (sr, block);
    juce::AudioBuffer<float> tmp (2, block);
    for (int pos = 0; pos < total; pos += block)
    {
        const int n = juce::jmin (block, total - pos);
        tmp.setSize (2, n, false, false, true);
        for (int ch = 0; ch < 2; ++ch) tmp.copyFrom (ch, 0, mix, ch, pos, n);
        fx.process (tmp, fp, bpm, fxEnabled);
        for (int ch = 0; ch < 2; ++ch) mix.copyFrom (ch, pos, tmp, ch, 0, n);
    }
    return mix;
}

void normalise (juce::AudioBuffer<float>& b, float peakDb)
{
    const float mag = b.getMagnitude (0, b.getNumSamples());
    if (mag > 1.0e-6f) b.applyGain (juce::Decibels::decibelsToGain (peakDb) / mag);
}

bool writeAudioFile (const juce::AudioBuffer<float>& b, double sr, const juce::File& f)
{
    if (f.hasFileExtension ("mp3")) return Mp3Writer::write (b, sr, f);

    f.deleteFile();
    juce::WavAudioFormat wav;
    std::unique_ptr<juce::OutputStream> os (f.createOutputStream());
    if (os == nullptr) return false;
    std::unique_ptr<juce::AudioFormatWriter> w (wav.createWriterFor (os.get(), sr, (unsigned int) b.getNumChannels(), 24, {}, 0));
    if (w == nullptr) return false;
    os.release();
    return w->writeFromAudioSampleBuffer (b, 0, b.getNumSamples());
}
} // namespace arp::OfflineRenderer
