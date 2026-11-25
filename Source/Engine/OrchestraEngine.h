// Bardbarian Orchestra - synthesis engine (pure C++17, no JUCE dependency)
// Shared by the plugin and the offline demo renderer so both sound identical.
#pragma once

#include <array>
#include <cstdint>
#include <memory>
#include <string>
#include <vector>

namespace bard
{

enum Instrument : int
{
    Horns = 0,
    Trumpets,
    Trombones,
    Tuba,
    Timpani,
    NumInstruments
};

const char* instrumentName (int index);
const char* instrumentId (int index); // "horns", "trumpets", ...

struct InstrumentParams
{
    float levelDb    = 0.0f;  // -60 .. +6
    float pan        = 0.0f;  // -1 .. +1  (offset relative to orchestral seat)
    float brightness = 0.5f;  // 0 .. 1
    float attack     = 0.5f;  // 0 .. 1  (0.5 = preset default)
    float release    = 0.5f;  // 0 .. 1  (0.5 = preset default)
};

struct GlobalParams
{
    float reverbSize = 0.7f;  // 0 .. 1
    float reverbMix  = 0.3f;  // 0 .. 1
    float masterDb   = 0.0f;  // -24 .. +6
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

    /** Bit i set = instrument i audible. Used by the renderer for solo stems. */
    void setInstrumentMask (uint32_t mask);

    void handleMidi (uint8_t status, uint8_t data1, uint8_t data2);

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
