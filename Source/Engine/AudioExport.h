// Bardbarian - offline rendering of a score and WAV / MP3 file writers (no JUCE).
#pragma once

#include "OrchestraEngine.h"
#include "Score.h"

#include <array>
#include <functional>
#include <string>
#include <vector>

namespace bard
{

struct RenderOptions
{
    double sampleRate = 48000.0;
    bool loopReady = true;       // render the middle of three passes: tails wrap in, the file loops seamlessly
    int loops = 1;               // passes back-to-back (when loopReady is false)
    double tailSeconds = 4.0;    // natural reverb tail after the last pass (when loopReady is false)
    uint32_t instrumentMask = 0xFFFFFFFFu;
    bool bypassLimiter = false;  // diagnostics
    std::function<bool (double progress01)> progress;   // return false to cancel
};

struct StereoBuffer
{
    std::vector<float> left, right;
    double sampleRate = 48000.0;
    size_t size() const { return left.size(); }
};

/** Renders a score through a fresh engine configured with the given sound settings. */
bool renderScore (const Score& score, const std::array<InstrumentParams, NumInstruments>& instruments,
                  const GlobalParams& global, const RenderOptions& options, StereoBuffer& out);

bool writeWav (const std::string& path, const StereoBuffer& audio, int bitsPerSample = 24);

/** MP3 via the bundled shine encoder (MPEG-1 Layer III, joint stereo, with a LAME/Xing info frame
    so players loop it gaplessly). 32 / 44.1 / 48 kHz input, 128..320 kbps. */
bool writeMp3 (const std::string& path, const StereoBuffer& audio, int kbps, std::string& error);

/** The same as above, into memory. */
bool encodeMp3 (const StereoBuffer& audio, int kbps, std::vector<uint8_t>& out, std::string& error);
std::vector<uint8_t> encodeWav (const StereoBuffer& audio, int bitsPerSample = 24);

} // namespace bard
