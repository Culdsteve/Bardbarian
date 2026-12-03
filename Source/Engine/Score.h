// Bardbarian - multitrack score: notes, controllers, lyrics, tempo and metre maps.
// Writes Standard MIDI Files and flattens to time-stamped events for playback.
#pragma once

#include <cstdint>
#include <string>
#include <vector>

namespace bard
{

constexpr int kPPQ = 480;

struct NoteEvent  { int tick, length, note, velocity; };
struct CcEvent    { int tick, controller, value; };
struct LyricEvent { int tick; std::string text; };
struct TempoEvent { int tick; double bpm; };              // quarter-note BPM
struct MeterEvent { int tick, numerator, denominator; };

struct Track
{
    std::string name;
    int instrument = 0;      // bard::Instrument, MIDI channel = instrument + 1
    int gmProgram = 0;       // General MIDI program for other synths (ignored by Bardbarian)
    std::vector<NoteEvent> notes;
    std::vector<CcEvent> ccs;
    std::vector<LyricEvent> lyrics;
};

/** One playable event, with its position in seconds (score tempo map) and in quarter notes. */
struct TimedEvent
{
    double seconds;
    double quarters;
    uint8_t status, data1, data2;
};

struct Score
{
    std::string title;
    int lengthTicks = 0;
    int keySharps = 0;        // key signature: -7..7
    bool keyMinor = true;
    std::vector<TempoEvent> tempos;   // sorted, first at tick 0
    std::vector<MeterEvent> meters;   // sorted, first at tick 0
    std::vector<Track> tracks;

    double tickToSeconds (double tick) const;
    double lengthSeconds() const { return tickToSeconds (lengthTicks); }
    double lengthQuarters() const { return (double) lengthTicks / kPPQ; }
    int numBars() const;
    bool empty() const { return tracks.empty() || lengthTicks <= 0; }

    /** Clips notes to the loop, removes same-pitch overlaps, sorts everything. */
    void tidy();

    /** Standard MIDI File, type 1, 480 PPQ. trackIndex < 0 = all tracks; otherwise the conductor
        track plus that one track. Every track ends exactly at lengthTicks, so the file loops. */
    std::vector<uint8_t> toMidiFile (int trackIndex = -1) const;

    /** All channel events in playback order (note-offs before controllers before note-ons at the same time). */
    std::vector<TimedEvent> flatten (uint32_t instrumentMask = 0xFFFFFFFFu) const;
};

bool writeBinaryFile (const std::string& path, const std::vector<uint8_t>& data);

} // namespace bard
