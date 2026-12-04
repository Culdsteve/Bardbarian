#pragma once
#include <juce_audio_basics/juce_audio_basics.h>

namespace arp::Mp3Writer
{
    /** Encodes a stereo (or mono) float buffer to MP3 using the embedded shine encoder.
        Resamples to 44.1 kHz when the rate is not natively supported. */
    bool write (const juce::AudioBuffer<float>& buffer, double sampleRate, const juce::File& file, int bitrateKbps = 192);
}
