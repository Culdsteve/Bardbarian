#pragma once
#include "Theory.h"
#include <juce_audio_basics/juce_audio_basics.h>
#include <juce_data_structures/juce_data_structures.h>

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

enum class GenMode { Arp = 0, Motif = 1, Theme = 2, Groove = 3, Phrase = 4 };
constexpr int numGenModes = 5;
/** Stored mode numbers (older files only know 0 / 1), clamped into range. */
inline GenMode genModeFromInt (int m) { return (GenMode) (m < 0 || m >= numGenModes ? 0 : m); }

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
    std::vector<Note> drums;  // battle drums (pitches = bard::perc keys, MIDI channel 10; empty = no drums)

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
    bool writeMidi (const Clip&, const juce::File&, int channel = 1);
    /** One track per clip (channel = track index + 1). Tempo / time signature from the first clip. */
    bool writeMidiTracks (const std::vector<Clip>&, const juce::File&);
    /** "D Lydian 90bpm - Name": key, scale and tempo in front of the clip name. */
    juce::String exportBaseName (const Clip&);
    /** The bass track as its own clip (name + " Bass"), or an empty clip when there is no bass. */
    Clip bassClip (const Clip&);
    /** Writes `f` (melody) and, when the clip has a bass, "<name> Bass.mid" next to it, and when it has
        drums, "<name> Drums.mid" (channel 10). Returns the files written. */
    juce::Array<juce::File> writeMidiWithBass (const Clip&, const juce::File& f);
    juce::File bassFileFor (const juce::File& melodyFile);
    /** The drum track as its own clip (name + " Drums"). */
    Clip drumsClip (const Clip&);
    juce::File drumsFileFor (const juce::File& melodyFile);   // "<name> Drums.mid"
    juce::File writeTempMidiForDrag (const Clip&);
}
} // namespace arp
