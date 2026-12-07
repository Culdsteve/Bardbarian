// Bardbarian - hybrid orchestral synthesis engine (pure C++17, no JUCE dependency)
// Shared by the plugin and the command-line renderer so both sound identical.
//
// "Hybrid" = three synthesis families in one engine:
//   * virtual-analog unison oscillators -> resonant filters -> formant banks (brass, strings, woodwinds, choir)
//   * modal (physical) membranes, bars and plates (timpani, drums, anvils, tam-tam)
//   * shaped noise (breath, bow, consonants, snares, cymbal wash)
#pragma once

#include <array>
#include <cstdint>
#include <memory>
#include <string>
#include <vector>

namespace bard
{

// Instrument index == MIDI channel - 1 (channel 10 is percussion, as in General MIDI)
enum Instrument : int
{
    Horns = 0,      // ch 1
    Trumpets,       // ch 2
    Trombones,      // ch 3
    Tuba,           // ch 4
    Timpani,        // ch 5
    LowStrings,     // ch 6  celli + basses
    HighStrings,    // ch 7  violins + violas
    Choir,          // ch 8  SATB, vowels via CC20
    Oboe,           // ch 9  oboe / English horn
    Percussion,     // ch 10 gran cassa, snare, toms, tam-tam, anvils, cymbal
    Flute,          // ch 11
    NumInstruments
};

const char* instrumentName (int index);
const char* instrumentId (int index);     // "horns", "trumpets", ...
const char* instrumentShortName (int index);
bool isModalInstrument (int index);       // timpani / percussion (no unison, vibrato, ...)

// Percussion key map (channel 10)
namespace perc
{
constexpr int GranCassa = 36, Snare = 38, SnareAccent = 40, TomLow = 41, TomLowMid = 43, TomMid = 45,
              TenorDrum = 47, TomHigh = 48, Cymbal = 49, TamTam = 52, AnvilLow = 54, AnvilHigh = 56;
}

// Choir vowels (CC20 value: 0 A, 1 E, 2 I, 3 O, 4 U; values >= 5 are clamped)
constexpr int kVowelCC = 20;

struct InstrumentParams
{
    float levelDb    = 0.0f;  // -60 .. +6
    float pan        = 0.0f;  // -1 .. +1
    float brightness = 0.5f;  // 0 .. 1   filter cutoff / mallet hardness
    float attack     = 0.5f;  // 0 .. 1   0.5 = instrument default
    float release    = 0.5f;  // 0 .. 1   0.5 = instrument default (ring time for modal)
    float ensemble   = 0.5f;  // 0 .. 1   unison detune + drift
    float drive      = 0.5f;  // 0 .. 1   saturation ("bronze-age grit")
    float vibrato    = 0.5f;  // 0 .. 1   vibrato depth
    float tone       = 0.5f;  // 0 .. 1   oscillator mix saw <-> pulse (modal: tuning -/+ 2 semitones)
};

struct GlobalParams
{
    float reverbSize = 0.7f;  // 0 .. 1
    float reverbMix  = 0.3f;  // 0 .. 1
    float masterDb   = -6.0f; // -24 .. +6
};

struct Preset
{
    std::string name;
    std::array<InstrumentParams, NumInstruments> inst;
    GlobalParams global;
};

const std::vector<Preset>& factoryPresets();

struct MidiEvent
{
    int sampleOffset;
    uint8_t status, data1, data2;
};

class OrchestraEngine
{
public:
    OrchestraEngine();
    ~OrchestraEngine();

    void prepare (double sampleRate, int maxBlockSize);
    void reset(); // silence everything, reset all controllers and random seeds

    void setInstrumentParams (int index, const InstrumentParams& p);
    void setGlobalParams (const GlobalParams& p);
    const InstrumentParams& getInstrumentParams (int index) const;
    const GlobalParams& getGlobalParams() const;

    /** Bit i set = instrument i audible. Used for solo stems. */
    void setInstrumentMask (uint32_t mask);

    /** -1: multitimbral (channel n plays instrument n-1). 0..10: every channel plays that instrument. */
    void setInputRouting (int instrumentOrMinusOne);

    /** Performance mode (used for the orchestral parts): overlapping notes on a channel slur from one
        pitch to the next without a new attack (when exactly one note is held), and strings play
        pizzicato when CC1 is at zero as the note starts. Off by default. */
    void setPerformanceMode (bool on);

    /** Channel messages: note on / off, pitch bend (RPN 0 sets the range, default +/-2 semitones),
        CC1 dynamics / timbre, CC2 breath (winds), CC7, CC11 expression, CC74 brightness, CC20 choir vowel. */
    void handleMidi (uint8_t status, uint8_t data1, uint8_t data2);
    void allNotesOff();

    /** Renders n samples (overwrites L/R), applying events at their sample offsets.
        Events must be sorted by sampleOffset. */
    void process (float* left, float* right, int numSamples, const MidiEvent* events, int numEvents);

    int getLatencySamples() const;

    /** Diagnostics only: bypass the master limiter (keeps its latency). */
    void setLimiterBypassed (bool shouldBypass);

private:
    void renderChunk (float* left, float* right, int start, int n);

    struct Impl;
    std::unique_ptr<Impl> impl;
};

} // namespace bard
