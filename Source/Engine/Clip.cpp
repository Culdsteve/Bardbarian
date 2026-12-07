#include "Clip.h"
#include "Orchestrator.h"
#include "OrchestraEngine.h"

namespace arp
{
const ScaleDef& Clip::scale() const
{
    const auto& s = Theory::scales();
    return s[(size_t) juce::jlimit (0, (int) s.size() - 1, scaleIndex)];
}

int Clip::numBars() const
{
    return juce::jmax (1, (int) std::ceil (lengthBeats / beatsPerBar() - 1.0e-6));
}

int Clip::degreeAtBeat (double beat) const
{
    if (progression.empty()) return 0;
    const int bar = (int) std::floor (beat / beatsPerBar());
    return progression[(size_t) (((bar % (int) progression.size()) + (int) progression.size()) % (int) progression.size())];
}

void Clip::sortNotes()
{
    auto less = [] (const Note& a, const Note& b) { return a.start < b.start || (a.start == b.start && a.pitch < b.pitch); };
    std::stable_sort (notes.begin(), notes.end(), less);
    std::stable_sort (bass.begin(), bass.end(), less);
}

void Clip::clampToLength()
{
    for (auto* v : { &notes, &bass })
    {
        v->erase (std::remove_if (v->begin(), v->end(), [this] (const Note& n)
        {
            return n.start >= lengthBeats - 1.0e-9 || n.start < -1.0e-9 || n.pitch < 0 || n.pitch > 127;
        }), v->end());
        for (auto& n : *v)
        {
            n.length = juce::jlimit (1.0 / 64.0, juce::jmax (1.0 / 64.0, lengthBeats - n.start), n.length);
            n.velocity = juce::jlimit (0.05f, 1.0f, n.velocity);
            n.gate = juce::jlimit (0.05f, 2.0f, n.gate);
        }
    }
    sortNotes();
}

bool Clip::anySelected() const
{
    for (auto& n : notes) if (n.selected) return true;
    return false;
}

bool Clip::sameContent (const Clip& o) const
{
    return name == o.name && notes == o.notes && bass == o.bass && parts == o.parts && key == o.key && scaleIndex == o.scaleIndex
           && sig == o.sig && saga == o.saga && section == o.section && bpm == o.bpm
           && progression == o.progression && lengthBeats == o.lengthBeats && grid == o.grid;
}

juce::ValueTree Clip::toValueTree() const
{
    juce::ValueTree v ("CLIP");
    v.setProperty ("name", name, nullptr);
    v.setProperty ("key", key, nullptr);
    v.setProperty ("scale", scaleIndex, nullptr);
    v.setProperty ("sigNum", sig.num, nullptr);
    v.setProperty ("sigDen", sig.den, nullptr);
    v.setProperty ("sigNum2", sig.num2, nullptr);
    v.setProperty ("saga", saga, nullptr);
    v.setProperty ("section", section, nullptr);
    v.setProperty ("bpm", bpm, nullptr);
    v.setProperty ("length", lengthBeats, nullptr);
    v.setProperty ("grid", grid, nullptr);
    v.setProperty ("octave", rootOctave, nullptr);
    v.setProperty ("mode", (int) mode, nullptr);
    v.setProperty ("style", style, nullptr);
    juce::StringArray prog;
    for (auto d : progression) prog.add (juce::String (d));
    v.setProperty ("prog", prog.joinIntoString (","), nullptr);
    auto addNotes = [&v] (const std::vector<Note>& list, const char* type)
    {
        for (auto& n : list)
        {
            juce::ValueTree nt (type);
            nt.setProperty ("p", n.pitch, nullptr);
            nt.setProperty ("s", n.start, nullptr);
            nt.setProperty ("l", n.length, nullptr);
            nt.setProperty ("v", n.velocity, nullptr);
            if (n.gate != 1.0f) nt.setProperty ("g", n.gate, nullptr);
            v.appendChild (nt, nullptr);
        }
    };
    addNotes (notes, "N");
    addNotes (bass, "B");   // bass track (1.4); older versions ignore it
    // orchestral parts (3.3): compact text, one "inst pitch start length velocity" per note
    for (int s = 0; s < NumOrchSections; ++s)
    {
        const auto& p = parts[(size_t) s];
        if (p.empty()) continue;
        juce::ValueTree pt ("PART");
        pt.setProperty ("sec", s, nullptr);
        pt.setProperty ("style", p.style, nullptr);
        juce::String ns, cs;
        ns.preallocateBytes (p.notes.size() * 28);
        for (auto& n : p.notes)
            ns << n.inst << ' ' << n.pitch << ' ' << juce::String (n.start, 6) << ' ' << juce::String (n.length, 6) << ' ' << n.velocity << ';';
        cs.preallocateBytes (p.ctrls.size() * 22);
        for (auto& c : p.ctrls)
            cs << c.inst << ' ' << c.type << ' ' << c.number << ' ' << c.value << ' ' << juce::String (c.beat, 6) << ';';
        pt.setProperty ("notes", ns, nullptr);
        pt.setProperty ("ctrls", cs, nullptr);
        v.appendChild (pt, nullptr);
    }
    return v;
}

Clip Clip::fromValueTree (const juce::ValueTree& v)
{
    Clip c;
    if (! v.isValid()) return c;
    c.name = v.getProperty ("name", c.name).toString();
    c.key = v.getProperty ("key", c.key);
    c.scaleIndex = v.getProperty ("scale", c.scaleIndex);
    c.sig.num = v.getProperty ("sigNum", 4);
    c.sig.den = v.getProperty ("sigDen", 4);
    c.sig.num2 = v.getProperty ("sigNum2", 0);
    c.saga = juce::jlimit (0, 6, (int) v.getProperty ("saga", 0));
    c.section = juce::jlimit (-1, 8, (int) v.getProperty ("section", 1));
    c.bpm = v.getProperty ("bpm", c.bpm);
    c.lengthBeats = v.getProperty ("length", c.lengthBeats);
    c.grid = v.getProperty ("grid", c.grid);
    c.rootOctave = v.getProperty ("octave", c.rootOctave);
    c.mode = (GenMode) (int) v.getProperty ("mode", 0);
    c.style = v.getProperty ("style", 0);
    auto prog = juce::StringArray::fromTokens (v.getProperty ("prog", "0").toString(), ",", "");
    c.progression.clear();
    for (auto& p : prog) if (p.isNotEmpty()) c.progression.push_back (p.getIntValue());
    if (c.progression.empty()) c.progression.push_back (0);
    for (auto nt : v)
    {
        if (nt.hasType ("PART"))
        {
            const int sec = nt.getProperty ("sec", -1);
            if (sec < 0 || sec >= NumOrchSections) continue;
            auto& p = c.parts[(size_t) sec];
            p.style = nt.getProperty ("style", 0);
            for (auto& item : juce::StringArray::fromTokens (nt.getProperty ("notes").toString(), ";", ""))
            {
                auto f = juce::StringArray::fromTokens (item, " ", "");
                if (f.size() < 5) continue;
                p.notes.push_back ({ f[0].getIntValue(), f[1].getIntValue(), f[2].getDoubleValue(), f[3].getDoubleValue(), f[4].getIntValue() });
            }
            for (auto& item : juce::StringArray::fromTokens (nt.getProperty ("ctrls").toString(), ";", ""))
            {
                auto f = juce::StringArray::fromTokens (item, " ", "");
                if (f.size() < 5) continue;
                p.ctrls.push_back ({ f[0].getIntValue(), f[1].getIntValue(), f[2].getIntValue(), f[3].getIntValue(), f[4].getDoubleValue() });
            }
            continue;
        }
        const bool isBass = nt.hasType ("B");
        if (! nt.hasType ("N") && ! isBass) continue;
        Note n;
        n.pitch = nt.getProperty ("p", 60);
        n.start = nt.getProperty ("s", 0.0);
        n.length = nt.getProperty ("l", 0.25);
        n.velocity = (float) (double) nt.getProperty ("v", 0.8);
        n.gate = (float) (double) nt.getProperty ("g", 1.0);
        (isBass ? c.bass : c.notes).push_back (n);
    }
    c.sortNotes();
    return c;
}

void Clip::addTimeSignatures (juce::MidiMessageSequence& seq, int ppq) const
{
    auto add = [&seq] (int n, int d, double beat, int ppqn)
    {
        auto ts = juce::MidiMessage::timeSignatureMetaEvent (n, d);
        ts.setTimeStamp (std::round (beat * ppqn));
        seq.addEvent (ts);
    };
    if (! sig.isPair()) { add (sig.num, sig.den, 0.0, ppq); return; }
    // alternating metres: one event per bar so every DAW shows 12/8 | 10/8 | 12/8 ...
    const double first = Theory::firstBarBeats (sig), pair = beatsPerBar();
    for (double b = 0.0; b < juce::jmax (lengthBeats, pair) - 1.0e-6; b += pair)
    {
        add (sig.num, sig.den, b, ppq);
        add (sig.num2, sig.den, b + first, ppq);
    }
}

juce::MidiFile Clip::toMidiFile (int channel) const
{
    constexpr int ppq = 960;
    juce::MidiMessageSequence seq;
    auto tempo = juce::MidiMessage::tempoMetaEvent ((int) std::round (60000000.0 / juce::jmax (1.0, bpm)));
    tempo.setTimeStamp (0);
    seq.addEvent (tempo);
    addTimeSignatures (seq, ppq);
    auto tn = juce::MidiMessage::textMetaEvent (3, name);
    tn.setTimeStamp (0);
    seq.addEvent (tn);

    for (auto& n : notes)
    {
        auto on = juce::MidiMessage::noteOn (channel, n.pitch, juce::jlimit (0.01f, 1.0f, n.velocity));
        on.setTimeStamp (std::round (n.start * ppq));
        auto off = juce::MidiMessage::noteOff (channel, n.pitch);
        off.setTimeStamp (std::round ((n.start + juce::jmax (1.0 / 64.0, n.playedLength())) * ppq));
        seq.addEvent (on);
        seq.addEvent (off);
    }
    seq.sort();
    seq.updateMatchedPairs();
    double last = lengthBeats;
    for (auto& n : notes) last = juce::jmax (last, n.start + juce::jmax (1.0 / 64.0, n.playedLength()));
    auto end = juce::MidiMessage::endOfTrack();
    end.setTimeStamp (std::round (last * ppq));
    seq.addEvent (end);

    juce::MidiFile mf;
    mf.setTicksPerQuarterNote (ppq);
    mf.addTrack (seq);
    return mf;
}

Clip Clip::fromMidiFile (const juce::MidiFile& mfIn, const juce::String& nm)
{
    Clip c;
    c.name = nm;
    auto mf = mfIn;
    const double ppq = mf.getTimeFormat() > 0 ? mf.getTimeFormat() : 960.0;
    double maxEnd = 0;
    for (int t = 0; t < mf.getNumTracks(); ++t)
    {
        auto seq = *mf.getTrack (t);
        seq.updateMatchedPairs();
        for (int i = 0; i < seq.getNumEvents(); ++i)
        {
            auto* e = seq.getEventPointer (i);
            const auto& m = e->message;
            if (m.isTempoMetaEvent()) c.bpm = 60.0 / juce::jmax (1.0e-6, m.getTempoSecondsPerQuarterNote());
            if (m.isTimeSignatureMetaEvent())
            {
                int nn, dd;
                m.getTimeSignatureInfo (nn, dd);
                if (m.getTimeStamp() <= 0.0) c.sig = { nn, dd };
                else if (c.sig.num2 == 0 && dd == c.sig.den && nn != c.sig.num
                         && std::abs (m.getTimeStamp() / ppq - Theory::firstBarBeats (c.sig)) < 1.0e-3)
                    c.sig.num2 = nn;   // a file that alternates two metres (as Bardbarian writes them)
            }
            if (m.isNoteOn())
            {
                Note n;
                n.pitch = m.getNoteNumber();
                n.velocity = m.getFloatVelocity();
                n.start = m.getTimeStamp() / ppq;
                const double off = e->noteOffObject != nullptr ? e->noteOffObject->message.getTimeStamp() / ppq : n.start + 0.25;
                n.length = juce::jmax (1.0 / 64.0, off - n.start);
                maxEnd = juce::jmax (maxEnd, n.end());
                c.notes.push_back (n);
            }
        }
    }
    const double bpb = c.beatsPerBar();
    c.lengthBeats = juce::jmax (bpb, std::ceil (maxEnd / bpb - 1.0e-6) * bpb);
    c.sortNotes();
    return c;
}

namespace ClipIO
{
juce::File userDir()
{
    auto d = juce::File::getSpecialLocation (juce::File::userDocumentsDirectory).getChildFile ("Bardbarian");
    d.createDirectory();
    return d;
}

juce::File userSubDir (const juce::String& sub)
{
    auto d = userDir().getChildFile (sub);
    d.createDirectory();
    return d;
}

juce::String safeFileName (const juce::String& name)
{
    auto s = juce::File::createLegalFileName (name.trim());
    return s.isEmpty() ? juce::String ("Bardbarian") : s;
}

bool writeMidi (const Clip& c, const juce::File& f)
{
    auto mf = c.toMidiFile();
    f.deleteFile();
    juce::FileOutputStream out (f);
    if (! out.openedOk()) return false;
    return mf.writeTo (out, 1);
}

bool writeMidiTracks (const std::vector<Clip>& clips, const juce::File& f)
{
    if (clips.empty()) return false;
    juce::MidiFile mf;
    mf.setTicksPerQuarterNote (960);
    for (size_t i = 0; i < clips.size(); ++i)
    {
        auto one = clips[i].toMidiFile ((int) i + 1);
        auto track = *one.getTrack (0);
        if (i > 0)
        {
            // only the first track carries tempo / time signature
            for (int e = track.getNumEvents(); --e >= 0;)
            {
                const auto& m = track.getEventPointer (e)->message;
                if (m.isTempoMetaEvent() || m.isTimeSignatureMetaEvent()) track.deleteEvent (e, false);
            }
        }
        mf.addTrack (track);
    }
    f.deleteFile();
    juce::FileOutputStream out (f);
    if (! out.openedOk()) return false;
    return mf.writeTo (out, 1);
}

juce::String exportBaseName (const Clip& c)
{
    // "Key Scale BPM Section - Name": the song type (section) sits after the BPM, before the name.
    static const char* sections[] = { "Intro", "Verse", "Pre-Chorus", "Chorus", "Bridge", "Breakdown",
                                      "Build-Up", "Climax", "Ending" };   // = Generator::sectionNames()
    const juce::String sec = c.section >= 0 && c.section < (int) std::size (sections) ? juce::String (" ") + sections[c.section] : juce::String();
    return Theory::keyNames()[juce::jlimit (0, 11, c.key)] + " " + juce::String (c.scale().name) + " "
           + juce::String ((int) std::round (c.bpm)) + "bpm" + sec + " - " + c.name;
}

Clip bassClip (const Clip& c)
{
    Clip b = c;
    b.notes = c.bass;
    b.bass.clear();
    b.name = c.name + " Bass";
    return b;
}

juce::File bassFileFor (const juce::File& melodyFile)
{
    return melodyFile.getSiblingFile (melodyFile.getFileNameWithoutExtension() + " Bass" + melodyFile.getFileExtension());
}

juce::Array<juce::File> writeMidiWithBass (const Clip& c, const juce::File& f)
{
    juce::Array<juce::File> files;
    Clip melody = c;
    melody.bass.clear();
    if (! writeMidi (melody, f)) return files;
    files.add (f);
    if (! c.bass.empty())
    {
        auto bf = bassFileFor (f);
        if (writeMidi (bassClip (c), bf)) files.add (bf);
    }
    return files;
}

juce::File partFileFor (const juce::File& melodyFile, int section)
{
    return melodyFile.getSiblingFile (melodyFile.getFileNameWithoutExtension() + " " + Orchestrator::sectionNames()[section]
                                      + melodyFile.getFileExtension());
}

bool writePartMidi (const Clip& c, int section, const juce::File& f)
{
    if (section < 0 || section >= NumOrchSections) return false;
    const auto& part = c.parts[(size_t) section];
    if (part.empty()) return false;
    constexpr int ppq = 960;
    auto tick = [] (double beat) { return std::round (juce::jmax (0.0, beat) * 960.0); };

    juce::MidiFile mf;
    mf.setTicksPerQuarterNote (ppq);
    double last = c.lengthBeats;
    for (auto& n : part.notes) last = juce::jmax (last, n.start + n.length);

    juce::MidiMessageSequence conductor;
    auto tempo = juce::MidiMessage::tempoMetaEvent ((int) std::round (60000000.0 / juce::jmax (1.0, c.bpm)));
    tempo.setTimeStamp (0);
    conductor.addEvent (tempo);
    c.addTimeSignatures (conductor, ppq);
    auto title = juce::MidiMessage::textMetaEvent (3, c.name + " " + Orchestrator::sectionNames()[section]);
    title.setTimeStamp (0);
    conductor.addEvent (title);
    auto end0 = juce::MidiMessage::endOfTrack();
    end0.setTimeStamp (tick (last));
    conductor.addEvent (end0);
    mf.addTrack (conductor);

    for (int inst : Orchestrator::instrumentsOf (section))
    {
        const int ch = Orchestrator::channelFor (inst);
        juce::MidiMessageSequence seq;
        auto tn = juce::MidiMessage::textMetaEvent (3, juce::String (bard::instrumentName (inst)));
        tn.setTimeStamp (0);
        seq.addEvent (tn);
        if (Orchestrator::gmProgram (inst) >= 0)
        {
            auto pc = juce::MidiMessage::programChange (ch, Orchestrator::gmProgram (inst));
            pc.setTimeStamp (0);
            seq.addEvent (pc);
        }
        bool any = false;
        for (auto& x : part.ctrls)
        {
            if (x.inst != inst) continue;
            auto m = x.type == 1 ? juce::MidiMessage::pitchWheel (ch, juce::jlimit (0, 16383, x.value))
                                 : juce::MidiMessage::controllerEvent (ch, x.number, juce::jlimit (0, 127, x.value));
            m.setTimeStamp (tick (x.beat));
            seq.addEvent (m);
        }
        for (auto& n : part.notes)
        {
            if (n.inst != inst) continue;
            any = true;
            const double s = juce::jmax (0.0, n.start), e = juce::jmax (s + 1.0 / 128.0, n.start + n.length);
            auto on = juce::MidiMessage::noteOn (ch, n.pitch, (juce::uint8) juce::jlimit (1, 127, n.velocity));
            on.setTimeStamp (tick (s));
            auto off = juce::MidiMessage::noteOff (ch, n.pitch);
            off.setTimeStamp (tick (e));
            seq.addEvent (on);
            seq.addEvent (off);
        }
        if (! any) continue;
        seq.sort();
        // at equal ticks: note-offs, then controllers, then note-ons (legato overlaps stay overlaps)
        std::vector<juce::MidiMessage> evs;
        for (int i = 0; i < seq.getNumEvents(); ++i) evs.push_back (seq.getEventPointer (i)->message);
        std::stable_sort (evs.begin(), evs.end(), [] (const juce::MidiMessage& a, const juce::MidiMessage& b)
        {
            if (a.getTimeStamp() != b.getTimeStamp()) return a.getTimeStamp() < b.getTimeStamp();
            auto rank = [] (const juce::MidiMessage& m) { return m.isMetaEvent() ? 0 : m.isNoteOff() ? 1 : m.isNoteOn() ? 3 : 2; };
            return rank (a) < rank (b);
        });
        juce::MidiMessageSequence sorted;
        for (auto& m : evs) sorted.addEvent (m);
        auto end = juce::MidiMessage::endOfTrack();
        end.setTimeStamp (tick (last));
        sorted.addEvent (end);
        mf.addTrack (sorted);
    }
    f.deleteFile();
    juce::FileOutputStream out (f);
    if (! out.openedOk()) return false;
    return mf.writeTo (out, 1);
}

juce::Array<juce::File> writeMidiWithParts (const Clip& c, const juce::File& f)
{
    auto files = writeMidiWithBass (c, f);
    if (files.isEmpty()) return files;
    for (int s = 0; s < NumOrchSections; ++s)
    {
        const auto pf = partFileFor (f, s);
        if (c.parts[(size_t) s].empty()) continue;
        if (writePartMidi (c, s, pf)) files.add (pf);
    }
    return files;
}

juce::File writeTempMidiForDrag (const Clip& c)
{
    auto dir = juce::File::getSpecialLocation (juce::File::tempDirectory).getChildFile ("BardbarianDrag");
    dir.createDirectory();
    auto f = dir.getChildFile (safeFileName (c.name) + ".mid");
    writeMidi (c, f);
    return f;
}
} // namespace ClipIO
} // namespace arp
