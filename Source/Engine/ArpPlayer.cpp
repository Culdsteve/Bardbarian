#include "ArpPlayer.h"
#include "Orchestrator.h"

namespace arp
{
juce::StringArray ArpPlayer::strumTypeNames()
{
    return { "Off", "Down", "Up", "Down-Up", "Up-Down", "Random", "Inside Out", "Outside In",
             "Harp Glide", "Lazy Drag", "Swell", "Rake", "Flam" };
}

void ArpPlayer::prepare (double sampleRate)
{
    sr = sampleRate;
    active.clear();
    active.reserve (1024);
    pending.clear();
    pending.reserve (1024);
    group.clear();
    group.reserve (1024);
    order.reserve (1024);
    partActive.clear();
    partActive.reserve (2048);
    partsBuf.ensureSize (65536);
    arrivedByWrap = false;
    shape.reserve (128);
    outBuf.ensureSize (16384);
    held.fill (0);
    heldCount.store (0);
    clipPos = 0;
    singleDone = false;
}

std::array<bool, 128> ArpPlayer::getActiveOut() const
{
    std::array<bool, 128> a {};
    for (size_t i = 0; i < 128; ++i) a[i] = activeFlags[i].load (std::memory_order_relaxed);
    return a;
}

void ArpPlayer::allNotesOff (juce::MidiBuffer& out, int offset)
{
    for (auto& a : active)
    {
        out.addEvent (juce::MidiMessage::noteOff (1, a.pitch), offset);
        activeFlags[(size_t) a.pitch].store (false);
    }
    active.clear();
    pending.clear();
    for (auto& f : activeFlags) f.store (false);
    for (int ch = 1; ch <= 16; ++ch)
    {
        out.addEvent (juce::MidiMessage::allNotesOff (ch), offset);
        out.addEvent (juce::MidiMessage::allSoundOff (ch), offset);
    }
    held.fill (0);
    heldCount.store (0);
    cutParts (offset);
}

void ArpPlayer::cutParts (int offset)
{
    for (auto& a : partActive) partsBuf.addEvent (juce::MidiMessage::noteOff (a.channel, a.pitch), offset);
    if (! partActive.empty())
        for (int ch = 2; ch <= 11; ++ch)
        {
            partsBuf.addEvent (juce::MidiMessage::controllerEvent (ch, 1, 0), offset);
            partsBuf.addEvent (juce::MidiMessage::allNotesOff (ch), offset);
        }
    partActive.clear();
}

void ArpPlayer::emitPartOffs (int s0, int s1)
{
    for (auto it = partActive.begin(); it != partActive.end();)
    {
        if (it->samplesLeft < (double) s1)
        {
            partsBuf.addEvent (juce::MidiMessage::noteOff (it->channel, it->pitch), juce::jlimit (s0, s1 - 1, (int) it->samplesLeft));
            it = partActive.erase (it);
        }
        else ++it;
    }
}

void ArpPlayer::emitParts (const Clip& c, double p0, double p1, int s0, int s1, double sampleCursor, double rate, int transpose,
                           bool freshZero, const Settings& s)
{
    const double len = c.lengthBeats;
    auto offsetOf = [&] (double beat) { return juce::jlimit (s0, s1 - 1, (int) (sampleCursor + (beat - p0) / rate)); };
    for (const auto& part : c.parts)
    {
        if (part.empty()) continue;
        for (const auto& x : part.ctrls)
        {
            if (x.beat < p0 - 1.0e-9 || x.beat >= p1 - 1.0e-9) continue;
            const int ch = Orchestrator::channelFor (x.inst);
            partsBuf.addEvent (x.type == 1 ? juce::MidiMessage::pitchWheel (ch, x.value) : juce::MidiMessage::controllerEvent (ch, x.number, x.value),
                               offsetOf (x.beat));
        }
        for (const auto& n : part.notes)
        {
            double at = n.start, length = n.length;
            if (n.start < 0)
            {
                // pushed before the downbeat: plays at the end of the previous pass when looping,
                // and at the very start (shortened) when playback starts from the top
                if (freshZero && p0 < 1.0e-9) { at = 0.0; length += n.start; }
                else if (s.loop) at = n.start + len;
                else continue;
            }
            if (at < p0 - 1.0e-9 || at >= p1 - 1.0e-9 || length <= 0) continue;
            const int ch = Orchestrator::channelFor (n.inst);
            const int pitch = Orchestrator::isDrum (n.inst) ? n.pitch : n.pitch + transpose;
            if (pitch < 0 || pitch > 127) continue;
            const int off = offsetOf (at);
            for (auto it = partActive.begin(); it != partActive.end(); ++it)
                if (it->channel == ch && it->pitch == pitch)
                {
                    partsBuf.addEvent (juce::MidiMessage::noteOff (ch, pitch), off);
                    partActive.erase (it);
                    break;
                }
            partsBuf.addEvent (juce::MidiMessage::noteOn (ch, pitch, (juce::uint8) juce::jlimit (1, 127, n.velocity)), off);
            if (partActive.size() < partActive.capacity())
                partActive.push_back ({ ch, pitch, off + juce::jmax (1.0, length / rate) });
        }
    }
}

void ArpPlayer::cutAll (juce::MidiBuffer& out, int offset, const Settings& s)
{
    for (auto& a : active)
    {
        out.addEvent (juce::MidiMessage::noteOff (s.outChannel, a.pitch), offset);
        if (s.recording && ! a.bass) recordFifo.push ({ a.pitch, 0.0f, recBeat, -1.0 });
        activeFlags[(size_t) a.pitch].store (false);
    }
    active.clear();
    pending.clear();
    cutParts (offset);
}

void ArpPlayer::buildShape (const Settings& s, int& transpose)
{
    shape.clear();
    transpose = 0;
    if (heldCount.load() <= 0)
    {
        // Transport playback without keys: chord mode expands every note at the clip's own key.
        if (s.chordMode)
        {
            const auto& types = Theory::chordTypes();
            for (auto iv : types[(size_t) juce::jlimit (0, (int) types.size() - 1, s.chordType)].intervals)
                shape.push_back (iv);
        }
        else shape.push_back (0);
        return;
    }

    int lowest = -1, count = 0;
    for (int i = 0; i < 128; ++i)
        if (held[(size_t) i] > 0) { if (lowest < 0) lowest = i; ++count; }
    if (lowest < 0) { shape.push_back (0); return; }

    auto c = std::atomic_load (&clip);
    const int root = c ? c->rootMidi() : 60;
    transpose = lowest - root;

    if (count == 1)
    {
        if (s.chordMode)
        {
            const auto& types = Theory::chordTypes();
            for (auto iv : types[(size_t) juce::jlimit (0, (int) types.size() - 1, s.chordType)].intervals)
                shape.push_back (iv);
        }
        else shape.push_back (0);
        return;
    }
    for (int i = lowest; i < 128; ++i)
        if (held[(size_t) i] > 0) shape.push_back (i - lowest);
}

void ArpPlayer::noteOn (juce::MidiBuffer& out, int pitch, float vel, double lenSamples, int offset, const Settings& s,
                        double beatAt, double clipPosAt, double strumBeats, bool bass)
{
    if (pitch < 0 || pitch > 127) return;
    for (auto it = active.begin(); it != active.end(); ++it)
        if (it->pitch == pitch)
        {
            out.addEvent (juce::MidiMessage::noteOff (s.outChannel, pitch), offset);
            if (s.recording && ! it->bass) recordFifo.push ({ pitch, 0.0f, beatAt, -1.0 });
            active.erase (it);
            break;
        }
    vel = juce::jlimit (0.01f, 1.0f, vel);
    out.addEvent (juce::MidiMessage::noteOn (s.outChannel, pitch, vel), offset);
    if (s.recording && ! bass) recordFifo.push ({ pitch, vel, beatAt, clipPosAt, strumBeats });   // the bass is never recorded
    if (active.size() < active.capacity())
        active.push_back ({ pitch, juce::jmax (1.0, lenSamples) + offset, bass });
    activeFlags[(size_t) pitch].store (true, std::memory_order_relaxed);
}

void ArpPlayer::emitGroup (juce::MidiBuffer& out, int offset, int s0, int s1, double rate, double beatsPerSample,
                           const Settings& s, double clipPosAt, double clipLen)
{
    // sort by pitch (insertion sort: no allocation) and merge duplicate pitches
    for (size_t i = 1; i < group.size(); ++i)
    {
        auto g = group[i];
        size_t j = i;
        while (j > 0 && group[j - 1].pitch > g.pitch) { group[j] = group[j - 1]; --j; }
        group[j] = g;
    }
    size_t w = 0;
    for (size_t i = 0; i < group.size(); ++i)
    {
        if (group[i].pitch < 0 || group[i].pitch > 127) continue;
        if (w > 0 && group[w - 1].pitch == group[i].pitch)
        {
            group[w - 1].vel = juce::jmax (group[w - 1].vel, group[i].vel);
            group[w - 1].lenBeats = juce::jmax (group[w - 1].lenBeats, group[i].lenBeats);
            continue;
        }
        group[w++] = group[i];
    }
    group.resize (w);
    const int n = (int) group.size();
    if (n == 0) return;

    auto type = (StrumType) juce::jlimit (0, (int) StrumType::Flam, s.strumType);
    const bool strum = type != StrumType::Off && s.strumMs > 0.05 && n > 1;
    const float vary = juce::jlimit (0.0f, 1.0f, s.strumVary);

    // ---- play order: order[rank] = index into group
    order.resize ((size_t) n);
    for (int i = 0; i < n; ++i) order[(size_t) i] = i;
    bool descending = type == StrumType::Up || type == StrumType::Rake;
    if (type == StrumType::DownUp) { descending = strumFlip; strumFlip = ! strumFlip; }
    if (type == StrumType::UpDown) { descending = ! strumFlip; strumFlip = ! strumFlip; }
    if (descending) std::reverse (order.begin(), order.end());
    if (type == StrumType::Random)
        for (int i = n - 1; i > 0; --i) std::swap (order[(size_t) i], order[(size_t) rng.nextInt (i + 1)]);
    if (type == StrumType::InsideOut || type == StrumType::OutsideIn)
    {
        const double mid = (n - 1) * 0.5;
        const bool inOut = type == StrumType::InsideOut;
        for (size_t i = 1; i < order.size(); ++i)
        {
            const int v = order[i];
            size_t j = i;
            auto key = [mid] (int idx) { return std::abs ((double) idx - mid); };
            while (j > 0 && (inOut ? key (order[j - 1]) > key (v) : key (order[j - 1]) < key (v))) { order[j] = order[j - 1]; --j; }
            order[j] = v;
        }
    }

    const double total = strum ? s.strumMs * (1.0 + vary * 0.4 * (rng.nextDouble() * 2.0 - 1.0)) : 0.0;
    const double step = n > 1 ? total / (n - 1) : 0.0;

    for (int rank = 0; rank < n; ++rank)
    {
        const auto& g = group[(size_t) order[(size_t) rank]];
        const double k = n > 1 ? (double) rank / (n - 1) : 0.0;
        double f = k;
        if (type == StrumType::HarpGlide) f = std::pow (k, 0.6);
        else if (type == StrumType::LazyDrag) f = std::pow (k, 1.8);
        else if (type == StrumType::Flam) f = rank == 0 ? 0.0 : 1.0;

        double ms = strum ? f * total : 0.0;
        if (strum && vary > 0 && rank > 0) ms += vary * 0.35 * step * (rng.nextDouble() * 2.0 - 1.0);
        ms = juce::jmax (0.0, ms);

        float vel = g.vel;
        if (strum && type == StrumType::Swell) vel *= (float) (0.55 + 0.45 * k);
        if (strum && type == StrumType::Rake) vel *= (float) (0.35 + 0.65 * k);
        if (strum && vary > 0) vel *= 1.0f + vary * 0.2f * (rng.nextFloat() * 2.0f - 1.0f);

        const double delay = ms * 0.001 * sr;
        const double lenSamples = g.lenBeats / rate;
        const double len = juce::jmax (lenSamples * 0.3, lenSamples - delay);
        const double due = offset + delay;
        if (due < (double) s1 || pending.size() >= pending.capacity())
        {
            const int o = juce::jlimit (s0, juce::jmax (s0, s1 - 1), (int) due);
            noteOn (out, g.pitch, vel, len, o, s, recBeat + (o - s0) * beatsPerSample, clipPosAt, (o - offset) * beatsPerSample);
        }
        else
        {
            pending.push_back ({ g.pitch, vel, len, due, clipPosAt, delay * beatsPerSample });
        }
    }
}

void ArpPlayer::firePending (juce::MidiBuffer& out, int s0, int s1, const Settings& s, double beatsPerSample)
{
    for (size_t i = 0; i < pending.size();)
    {
        auto& p = pending[i];
        if (p.due < (double) s1)
        {
            const int o = juce::jlimit (s0, s1 - 1, (int) p.due);
            const auto copy = p;
            pending[i] = pending.back();
            pending.pop_back();
            noteOn (out, copy.pitch, copy.vel, copy.lenSamples - (o - copy.due), o, s, recBeat + (o - s0) * beatsPerSample, copy.clipPos,
                    copy.strumBeats);
        }
        else ++i;
    }
}

void ArpPlayer::emitDueOffs (juce::MidiBuffer& out, int s0, int s1, const Settings& s, double beatsPerSample)
{
    // samplesLeft is measured from the start of the current block.
    for (auto it = active.begin(); it != active.end();)
    {
        if (it->samplesLeft < (double) s1)
        {
            const int off = juce::jlimit (s0, s1 - 1, (int) it->samplesLeft);
            out.addEvent (juce::MidiMessage::noteOff (s.outChannel, it->pitch), off);
            if (s.recording && ! it->bass) recordFifo.push ({ it->pitch, 0.0f, recBeat + (off - s0) * beatsPerSample, -1.0 });
            activeFlags[(size_t) it->pitch].store (false, std::memory_order_relaxed);
            it = active.erase (it);
        }
        else ++it;
    }
}

void ArpPlayer::advance (juce::MidiBuffer& out, int s0, int s1, double beatsPerSample, const Settings& s)
{
    if (s1 <= s0) return;
    auto c = std::atomic_load (&clip);
    const int seg = s1 - s0;

    firePending (out, s0, s1, s, beatsPerSample);
    emitDueOffs (out, s0, s1, s, beatsPerSample);
    emitPartOffs (s0, s1);

    const bool keysDown = heldCount.load() > 0;
    const bool clipRuns = keysDown || s.transportPlaying;

    if (c != nullptr && clipRuns && ! singleDone && c->lengthBeats > 0)
    {
        const double len = c->lengthBeats;
        const double rate = beatsPerSample * juce::jlimit (0.0625, 8.0, s.speed); // clip beats per sample
        double p0 = juce::jlimit (0.0, len, clipPos);
        if (p0 >= len - 1.0e-9) p0 = s.loop ? 0.0 : len;
        double remaining = seg * rate;
        double sampleCursor = s0;
        int transpose = 0;
        buildShape (s, transpose);
        transpose += juce::jlimit (-3, 3, s.octave) * 12;
        const auto& notes = c->notes;
        const size_t N = notes.size();

        const bool anyParts = s.playParts && c->hasParts();
        while (remaining > 1.0e-12 && p0 < len)
        {
            const double p1 = juce::jmin (len, p0 + remaining);
            const bool freshZero = p0 < 1.0e-9 && ! arrivedByWrap;
            size_t i = 0;
            while (i < N)
            {
                const auto& n = notes[i];
                if (n.start >= p0 - 1.0e-9 && n.start < p1 - 1.0e-9)
                {
                    const double st = n.start;
                    const int off = juce::jlimit (s0, s1 - 1, (int) (sampleCursor + (st - p0) / rate));
                    group.clear();
                    size_t j = i;
                    while (j < N && std::abs (notes[j].start - st) < 1.0e-6)
                    {
                        for (auto iv : shape)
                            if (group.size() < group.capacity())
                                group.push_back ({ notes[j].pitch + transpose + iv, notes[j].velocity, notes[j].playedLength() });
                        ++j;
                    }
                    emitGroup (out, off, s0, s1, rate, beatsPerSample, s, st, len);
                    i = j;
                }
                else ++i;
            }
            // bass track: played as written (no chord shape, no strum), transposed with the keys / octave
            for (const auto& b : c->bass)
                if (b.start >= p0 - 1.0e-9 && b.start < p1 - 1.0e-9)
                {
                    const int off = juce::jlimit (s0, s1 - 1, (int) (sampleCursor + (b.start - p0) / rate));
                    noteOn (out, b.pitch + transpose, b.velocity, b.playedLength() / rate, off, s,
                            recBeat + (off - s0) * beatsPerSample, b.start, 0.0, true);
                }
            // orchestral parts: as written on their own channels (no chord shape, no strum), transposed with the keys
            if (anyParts) emitParts (*c, p0, p1, s0, s1, sampleCursor, rate, transpose, freshZero, s);
            const double consumed = p1 - p0;
            remaining -= consumed;
            sampleCursor += consumed / rate;
            p0 = p1;
            arrivedByWrap = false;
            if (p0 >= len - 1.0e-9)
            {
                if (s.loop) { p0 = 0.0; arrivedByWrap = true; }
                else { singleDone = true; singleFinished.store (true); remaining = 0; p0 = len; }
            }
        }
        clipPos = p0;
        running.store (true);
    }
    else running.store (false);

    playhead.store (clipPos);
    recBeat += seg * beatsPerSample;
}

void ArpPlayer::process (juce::MidiBuffer& midi, int numSamples, double bpm, const Settings& s)
{
    auto& out = outBuf;
    out.clear();
    partsBuf.clear();
    const double beatsPerSample = (juce::jmax (1.0, bpm) / 60.0) / sr;
    auto c = std::atomic_load (&clip);
    const double len = c != nullptr ? c->lengthBeats : 0.0;

    const double target = seekTarget.exchange (-1.0);
    if (target >= 0.0)
    {
        clipPos = len > 0 ? juce::jlimit (0.0, juce::jmax (0.0, len - 1.0e-6), target) : 0.0;
        singleDone = false;
        arrivedByWrap = false;
    }

    if (s.recording && ! wasRecording) recBeat = 0;
    wasRecording = s.recording;

    if (s.transportPlaying && ! wasPlaying)
    {
        arrivedByWrap = false;
        if (singleDone || (len > 0 && clipPos >= len - 1.0e-9)) { clipPos = 0; singleDone = false; }
    }
    if (! s.transportPlaying && wasPlaying && heldCount.load() == 0)
        cutAll (out, 0, s);
    wasPlaying = s.transportPlaying;

    int cursor = 0;
    for (const auto meta : midi)
    {
        const auto m = meta.getMessage();
        const int pos = juce::jlimit (0, juce::jmax (0, numSamples - 1), meta.samplePosition);
        advance (out, cursor, pos, beatsPerSample, s);
        cursor = juce::jmax (cursor, pos);

        if (m.isNoteOn())
        {
            const bool first = heldCount.load() == 0;
            if (held[(size_t) m.getNoteNumber()] == 0) heldCount.store (heldCount.load() + 1);
            held[(size_t) m.getNoteNumber()] = juce::jmax (1, (int) m.getVelocity());
            if (first)
            {
                singleDone = false;
                strumFlip = false;
                if (len > 0 && clipPos >= len - 1.0e-9) clipPos = 0;
                arrivedByWrap = false;
            }
        }
        else if (m.isNoteOff())
        {
            if (held[(size_t) m.getNoteNumber()] > 0)
            {
                held[(size_t) m.getNoteNumber()] = 0;
                heldCount.store (juce::jmax (0, heldCount.load() - 1));
                if (heldCount.load() == 0)
                {
                    // Keyed notes follow the sequencer only while keys are held.
                    cutAll (out, pos, s);
                    if (s.restartOnRelease) { clipPos = 0; singleDone = false; }
                    playhead.store (clipPos);
                }
            }
        }
        else if (m.isAllNotesOff() || m.isAllSoundOff())
        {
            allNotesOff (out, pos);
        }
        else
        {
            out.addEvent (m, pos); // CC, pitch-bend, etc. pass through
        }
    }
    advance (out, cursor, numSamples, beatsPerSample, s);

    // Re-base pending note-on / note-off times to the next block.
    for (auto& a : active) a.samplesLeft -= numSamples;
    for (auto& a : partActive) a.samplesLeft -= numSamples;
    for (auto& p : pending) p.due -= numSamples;
    recBeatPublic.store (recBeat);
    midi.swapWith (out);
}
} // namespace arp
