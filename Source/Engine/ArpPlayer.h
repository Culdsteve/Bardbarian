#pragma once
#include "Clip.h"
#include <atomic>
#include <memory>
#include <bitset>

namespace arp
{
struct RecEvent
{
    int pitch = 60;
    float velocity = 0;   // 0 => note-off
    double beat = 0;      // real beats since recording started
    double clipPos = -1;  // position inside the clip (clip beats, wrapped) for note-ons; -1 = unknown
    double strum = 0;     // strum delay included in `beat` (real beats); lets quantize keep the strum
};

/** Lock-free single-producer (audio) / single-consumer (message) recording FIFO. */
class RecordFifo
{
public:
    RecordFifo() : fifo (8192) { events.resize (8192); }
    void push (const RecEvent& e)
    {
        int s1, n1, s2, n2;
        fifo.prepareToWrite (1, s1, n1, s2, n2);
        if (n1 > 0) events[(size_t) s1] = e;
        else if (n2 > 0) events[(size_t) s2] = e;
        fifo.finishedWrite (n1 + n2);
    }
    template <typename Fn> void drain (Fn&& fn)
    {
        int s1, n1, s2, n2;
        fifo.prepareToRead (fifo.getNumReady(), s1, n1, s2, n2);
        for (int i = 0; i < n1; ++i) fn (events[(size_t) (s1 + i)]);
        for (int i = 0; i < n2; ++i) fn (events[(size_t) (s2 + i)]);
        fifo.finishedRead (n1 + n2);
    }
private:
    juce::AbstractFifo fifo;
    std::vector<RecEvent> events;
};

/** Strum orders / curves. Keep in sync with strumTypeNames(). */
enum class StrumType
{
    Off = 0, Down, Up, DownUp, UpDown, Random, InsideOut, OutsideIn, HarpGlide, LazyDrag, Swell, Rake, Flam
};

/** Real-time clip player.
    - Transport playback (loop / single), resumable from any position, seekable.
    - Keyed playback: held keys play the clip transposed to the key(s). With chord mode on, a
      single key expands every note into the selected chord type.
    - Strum: groups of simultaneous notes are spread in time by a selectable strum type.
    - Octave shift, per-note gate, restart-on-release.
    - Everything emitted is pushed to the record FIFO while recording. */
class ArpPlayer
{
public:
    struct Settings
    {
        bool transportPlaying = false;  // Play button or host transport
        bool loop = true;
        bool chordMode = false;
        int chordType = 1;              // index into Theory::chordTypes(); used when one key is held
        double speed = 1.0;
        bool recording = false;
        int outChannel = 1;
        bool restartOnRelease = true;   // releasing every key returns the motif to its start
        int octave = 0;                 // -3 .. +3
        int strumType = 0;              // StrumType
        double strumMs = 0.0;           // total spread of one strum
        float strumVary = 0.0f;         // 0..1 randomisation
        bool playParts = true;          // orchestral parts (strings, woodwinds, brass, drums) on their own channels
    };

    static juce::StringArray strumTypeNames();

    void prepare (double sampleRate);
    void setClip (std::shared_ptr<const Clip> c) { std::atomic_store (&clip, std::move (c)); }
    std::shared_ptr<const Clip> getClip() const { return std::atomic_load (&clip); }

    /** Consumes `midi` (live input) and replaces it with the output stream. */
    void process (juce::MidiBuffer& midi, int numSamples, double bpm, const Settings&);
    void allNotesOff (juce::MidiBuffer& out, int sampleOffset);

    /** The orchestral parts' MIDI of the last process() call (channels 2-11: notes, CC curves,
        pitch bend). Kept apart from the melody so it can be routed to the parts orchestra. */
    const juce::MidiBuffer& getPartsMidi() const { return partsBuf; }

    void resetPosition() { seek (0.0); }
    /** Move the playhead (clip beats). Safe from any thread. */
    void seek (double beat) { seekTarget.store (juce::jmax (0.0, beat)); playhead.store (juce::jmax (0.0, beat)); }
    double getPlayheadBeat() const { return playhead.load(); }
    double getRecordBeat() const { return recBeatPublic.load(); }
    bool isSounding() const { return running.load(); }
    bool consumeSinglePassFinished() { return singleFinished.exchange (false); }
    std::array<bool, 128> getActiveOut() const;
    int getHeldCount() const { return heldCount.load(); }

    RecordFifo recordFifo;

private:
    struct Active { int pitch; double samplesLeft; bool bass = false; };
    struct Pending { int pitch; float vel; double lenSamples; double due; double clipPos; double strumBeats; };
    struct GroupNote { int pitch; float vel; double lenBeats; };
    struct PartActive { int channel; int pitch; double samplesLeft; };

    std::shared_ptr<const Clip> clip;
    double sr = 44100;
    double clipPos = 0, recBeat = 0;
    bool wasRecording = false, wasPlaying = false, singleDone = false, strumFlip = false;
    std::array<int, 128> held {};      // velocity (0 = up)
    std::vector<Active> active;
    std::vector<Pending> pending;
    std::vector<GroupNote> group;
    std::vector<int> order;
    std::vector<int> shape;
    juce::MidiBuffer outBuf, partsBuf;
    std::vector<PartActive> partActive;
    bool arrivedByWrap = false;
    juce::Random rng { 0x5eed };
    std::atomic<double> playhead { 0 }, seekTarget { -1.0 }, recBeatPublic { 0 };
    std::atomic<bool> running { false }, singleFinished { false };
    std::atomic<int> heldCount { 0 };
    std::array<std::atomic<bool>, 128> activeFlags {};

    void noteOn (juce::MidiBuffer& out, int pitch, float vel, double lenSamples, int offset, const Settings&, double beatAt, double clipPosAt,
                 double strumBeats = 0.0, bool bass = false);
    void emitGroup (juce::MidiBuffer& out, int offset, int s0, int s1, double rate, double beatsPerSample,
                    const Settings&, double clipPosAt, double clipLen);
    void advance (juce::MidiBuffer& out, int s0, int s1, double beatsPerSample, const Settings&);
    void firePending (juce::MidiBuffer& out, int s0, int s1, const Settings&, double beatsPerSample);
    void emitDueOffs (juce::MidiBuffer& out, int s0, int s1, const Settings&, double beatsPerSample);
    void cutAll (juce::MidiBuffer& out, int offset, const Settings&);
    void cutParts (int offset);
    void emitPartOffs (int s0, int s1);
    void emitParts (const Clip&, double p0, double p1, int s0, int s1, double sampleCursor, double rate, int transpose,
                    bool freshZero, const Settings&);
    void buildShape (const Settings&, int& transpose);
};
} // namespace arp
