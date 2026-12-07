#pragma once
#include "Theory.h"
#include <juce_audio_basics/juce_audio_basics.h>
#include <juce_data_structures/juce_data_structures.h>
#include <array>

namespace arp
{
struct Note
{
    int pitch = 60;
    double start = 0.0;    // in quarter-note beats
    double length = 0.25;  // in beats
    float velocity = 0.8f;
    bool selected = false;
    float gate = 1.0f;     // played length = length * gate (0.05 .. 2.0)

    double end() const { return start + length; }
    double playedLength() const { return length * (double) gate; }
    bool operator== (const Note& o) const
    {
        return pitch == o.pitch && start == o.start && length == o.length
               && velocity == o.velocity && selected == o.selected && gate == o.gate;
    }
};

enum class GenMode { Arp = 0, Motif = 1 };

/** The four orchestral sections the Strings / Woodwinds / Brass / Drums buttons add. */
enum OrchSection { SecStrings = 0, SecWoodwinds, SecBrass, SecDrums, NumOrchSections };

/** One performed note of an orchestral part. `inst` is a bard::Instrument (horns, violins, flute,
    percussion ...); its MIDI channel comes from Orchestrator::channelFor(). Times are clip beats; a
    note may start up to a few milliseconds before 0 (brass pushed early): the player wraps it to
    the end of the loop. */
struct PartNote
{
    int inst = 0;
    int pitch = 60;
    double start = 0.0;
    double length = 0.25;
    int velocity = 100;     // 1..127, written as is
    bool operator== (const PartNote& o) const
    {
        return inst == o.inst && pitch == o.pitch && start == o.start && length == o.length && velocity == o.velocity;
    }
};

/** A controller or pitch-bend point of an orchestral part: type 0 = CC (number, value 0..127),
    type 1 = 14-bit pitch bend (value 0..16383, 8192 = centre). */
struct PartCtrl
{
    int inst = 0;
    int type = 0;
    int number = 1;
    int value = 0;
    double beat = 0.0;
    bool operator== (const PartCtrl& o) const
    {
        return inst == o.inst && type == o.type && number == o.number && value == o.value && beat == o.beat;
    }
};

/** A generated orchestral part (strings, woodwinds, brass or drums): notes plus its performance
    data (CC1 / CC11 / CC2 / CC74 curves and pitch bend), already phrased in the chosen play style. */
struct SectionPart
{
    int style = 0;
    std::vector<PartNote> notes;
    std::vector<PartCtrl> ctrls;
    bool empty() const { return notes.empty(); }
    void clear() { notes.clear(); ctrls.clear(); }
    bool operator== (const SectionPart& o) const { return style == o.style && notes == o.notes && ctrls == o.ctrls; }
    bool operator!= (const SectionPart& o) const { return ! (*this == o); }
};

/** A single-track polyphonic clip plus its musical context. */
struct Clip
{
    juce::String name { "Untitled Glade" };
    std::vector<Note> notes;
    int key = 9;              // A
    int scaleIndex = 1;       // natural minor
    TimeSig sig {};
    double bpm = 90.0;
    std::vector<int> progression { 0, 5, 2, 6 };
    double lengthBeats = 16.0;
    double grid = 0.25;       // beats per grid step
    int rootOctave = 4;       // octave of the key root used for generation
    GenMode mode = GenMode::Arp;
    int style = 0;
    int saga = 0;             // Bardbarian music style (Forge March, Wheel of Toil, ...)
    int section = 1;          // song section the notes were shaped for (Intro, Verse, Chorus ...); -1 = none (a chained pattern)
    std::vector<Note> bass;   // separate bass track (empty = no bass)
    std::array<SectionPart, NumOrchSections> parts;   // Strings, Woodwinds, Brass, Drums (empty = off)

    bool hasParts() const { for (auto& p : parts) if (! p.empty()) return true; return false; }

    const ScaleDef& scale() const;
    int rootMidi() const { return (rootOctave + 1) * 12 + key; }
    double beatsPerBar() const { return Theory::beatsPerBar (sig); }
    int numBars() const;
    /** progression degree active at the given beat (one chord per bar, cycling). */
    int degreeAtBeat (double beat) const;

    void sortNotes();
    void clampToLength();
    bool anySelected() const;

    juce::ValueTree toValueTree() const;
    static Clip fromValueTree (const juce::ValueTree&);

    juce::MidiFile toMidiFile (int channel = 1) const;
    /** Time signature meta events for the whole clip (alternating pairs get one per bar). */
    void addTimeSignatures (juce::MidiMessageSequence&, int ppq) const;
    static Clip fromMidiFile (const juce::MidiFile&, const juce::String& name);
    bool sameContent (const Clip& o) const;
};

namespace ClipIO
{
    juce::File userDir();                         // Documents/Bardbarian
    juce::File userSubDir (const juce::String&);  // Documents/Bardbarian/<sub>
    juce::String safeFileName (const juce::String& name);
    bool writeMidi (const Clip&, const juce::File&);
    /** One track per clip (channel = track index + 1). Tempo / time signature from the first clip. */
    bool writeMidiTracks (const std::vector<Clip>&, const juce::File&);
    /** "D Lydian 90bpm - Name": key, scale and tempo in front of the clip name. */
    juce::String exportBaseName (const Clip&);
    /** The bass track as its own clip (name + " Bass"), or an empty clip when there is no bass. */
    Clip bassClip (const Clip&);
    /** Writes `f` (melody) and, when the clip has a bass, "<name> Bass.mid" next to it. Returns the files written. */
    juce::Array<juce::File> writeMidiWithBass (const Clip&, const juce::File& f);
    juce::File bassFileFor (const juce::File& melodyFile);
    /** "<name> Strings.mid", "<name> Woodwinds.mid" ... next to the melody file. */
    juce::File partFileFor (const juce::File& melodyFile, int section);
    /** One Type-1 file for an orchestral part: a track per instrument on its own channel, with
        every note, CC curve and pitch-bend point the play style generated. */
    bool writePartMidi (const Clip&, int section, const juce::File&);
    /** Melody (+ bass) + one file per orchestral part that has notes. Returns the files written. */
    juce::Array<juce::File> writeMidiWithParts (const Clip&, const juce::File& f);
    juce::File writeTempMidiForDrag (const Clip&);
}
} // namespace arp
