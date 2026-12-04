#include "Mp3Writer.h"

extern "C"
{
#include "layer3.h"
}

namespace arp::Mp3Writer
{
bool write (const juce::AudioBuffer<float>& in, double sampleRate, const juce::File& file, int bitrate)
{
    const int channels = juce::jlimit (1, 2, in.getNumChannels());
    juce::AudioBuffer<float> src;
    double rate = sampleRate;

    const int sr = (int) std::round (sampleRate);
    if (sr != 44100 && sr != 48000 && sr != 32000)
    {
        rate = 44100.0;
        const double ratio = sampleRate / rate;
        const int outLen = (int) std::ceil (in.getNumSamples() / ratio);
        src.setSize (channels, outLen);
        for (int c = 0; c < channels; ++c)
        {
            juce::LagrangeInterpolator interp;
            interp.process (ratio, in.getReadPointer (c), src.getWritePointer (c), outLen, in.getNumSamples(), 0);
        }
    }
    else
    {
        src.makeCopyOf (in);
    }

    shine_config_t cfg;
    shine_set_config_mpeg_defaults (&cfg.mpeg);
    cfg.wave.samplerate = (int) rate;
    cfg.wave.channels = channels == 2 ? PCM_STEREO : PCM_MONO;
    cfg.mpeg.mode = channels == 2 ? JOINT_STEREO : MONO;
    cfg.mpeg.bitr = bitrate;
    if (shine_check_config (cfg.wave.samplerate, cfg.mpeg.bitr) < 0) cfg.mpeg.bitr = 128;

    shine_t enc = shine_initialise (&cfg);
    if (enc == nullptr) return false;

    file.deleteFile();
    juce::FileOutputStream out (file);
    if (! out.openedOk()) { shine_close (enc); return false; }

    const int spp = shine_samples_per_pass (enc);
    std::vector<int16_t> frame ((size_t) (spp * channels));
    const int total = src.getNumSamples();
    for (int pos = 0; pos < total; pos += spp)
    {
        for (int i = 0; i < spp; ++i)
            for (int c = 0; c < channels; ++c)
            {
                const float v = (pos + i < total) ? src.getSample (c, pos + i) : 0.0f;
                frame[(size_t) (i * channels + c)] = (int16_t) juce::jlimit (-32767.0f, 32767.0f, v * 32767.0f);
            }
        int written = 0;
        unsigned char* data = shine_encode_buffer_interleaved (enc, frame.data(), &written);
        if (written > 0) out.write (data, (size_t) written);
    }
    int written = 0;
    unsigned char* data = shine_flush (enc, &written);
    if (written > 0) out.write (data, (size_t) written);
    shine_close (enc);
    out.flush();
    return true;
}
} // namespace arp::Mp3Writer
