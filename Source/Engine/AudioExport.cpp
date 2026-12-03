#include "AudioExport.h"

#include "shine.h"

#include <algorithm>
#include <cmath>
#include <cstring>

namespace bard
{

bool renderScore (const Score& score, const std::array<InstrumentParams, NumInstruments>& instruments,
                  const GlobalParams& global, const RenderOptions& opt, StereoBuffer& out)
{
    const double rate = opt.sampleRate;
    out.sampleRate = rate;
    out.left.clear();
    out.right.clear();
    if (score.empty()) return false;

    const auto events = score.flatten();
    const double loopSeconds = score.lengthSeconds();

    OrchestraEngine engine;
    const int block = 512;
    engine.prepare (rate, block);
    for (int i = 0; i < NumInstruments; ++i) engine.setInstrumentParams (i, instruments[(size_t) i]);
    engine.setGlobalParams (global);
    engine.setInstrumentMask (opt.instrumentMask);
    engine.setLimiterBypassed (opt.bypassLimiter);
    engine.reset();

    // loop-ready: a warm-up pass, the kept pass and a third pass, so the reverb and drum tails of the
    // previous pass are in the start and the limiter look-ahead sees the next downbeat
    const int passes = opt.loopReady ? 3 : std::max (1, opt.loops);
    const int latency = engine.getLatencySamples();
    const int64_t passSamples = (int64_t) std::llround (loopSeconds * rate);
    const int64_t musicEnd = (int64_t) std::llround ((opt.loopReady ? 2 : passes) * loopSeconds * rate);
    const int64_t outStart = opt.loopReady ? passSamples : 0;
    const int64_t outEnd = opt.loopReady ? musicEnd : musicEnd + (int64_t) std::llround (opt.tailSeconds * rate);
    const int64_t total = outEnd + latency;

    struct Abs { int64_t pos; MidiEvent ev; };
    std::vector<Abs> all;
    all.reserve (events.size() * (size_t) passes);
    for (int p = 0; p < passes; ++p)
        for (const auto& e : events)
            all.push_back ({ (int64_t) std::llround ((p * loopSeconds + e.seconds) * rate), { 0, e.status, e.data1, e.data2 } });

    const size_t outLen = (size_t) (outEnd - outStart);
    out.left.assign (outLen, 0.0f);
    out.right.assign (outLen, 0.0f);

    std::vector<float> L ((size_t) block), R ((size_t) block);
    std::vector<MidiEvent> blockEvents;
    size_t ei = 0;
    int64_t nextReport = 0;
    for (int64_t pos = 0; pos < total; pos += block)
    {
        const int n = (int) std::min<int64_t> (block, total - pos);
        blockEvents.clear();
        while (ei < all.size() && all[ei].pos < pos + n)
        {
            auto ev = all[ei].ev;
            ev.sampleOffset = (int) std::max<int64_t> (0, all[ei].pos - pos);
            blockEvents.push_back (ev);
            ++ei;
        }
        engine.process (L.data(), R.data(), n, blockEvents.data(), (int) blockEvents.size());
        for (int i = 0; i < n; ++i)
        {
            const int64_t o = pos + i - latency - outStart;   // compensate the limiter look-ahead
            if (o >= 0 && o < (int64_t) outLen)
            {
                out.left[(size_t) o] = L[(size_t) i];
                out.right[(size_t) o] = R[(size_t) i];
            }
        }
        if (opt.progress && pos >= nextReport)
        {
            nextReport = pos + (int64_t) rate / 4;
            if (! opt.progress ((double) pos / (double) total)) return false;
        }
    }

    if (! opt.loopReady && opt.tailSeconds > 0.0)
    {
        const int64_t fadeLen = std::min<int64_t> ((int64_t) rate, outEnd - musicEnd);
        const int64_t startFade = (int64_t) outLen - fadeLen;
        for (int64_t i = 0; i < fadeLen; ++i)
        {
            const float g = 1.0f - (float) i / (float) fadeLen;
            out.left[(size_t) (startFade + i)] *= g;
            out.right[(size_t) (startFade + i)] *= g;
        }
    }
    if (opt.progress) opt.progress (1.0);
    return true;
}

// ---------------------------------------------------------------------------
namespace
{
void le16 (std::vector<uint8_t>& o, uint32_t v) { o.push_back ((uint8_t) v); o.push_back ((uint8_t) (v >> 8)); }
void le32 (std::vector<uint8_t>& o, uint32_t v) { le16 (o, v & 0xFFFF); le16 (o, v >> 16); }

// TPDF dither, deterministic
struct Dither
{
    uint32_t s = 0x2545F491u;
    float next()
    {
        s ^= s << 13; s ^= s >> 17; s ^= s << 5;
        const float a = (float) (s & 0xFFFF) / 65536.0f;
        s ^= s << 13; s ^= s >> 17; s ^= s << 5;
        const float b = (float) (s & 0xFFFF) / 65536.0f;
        return a - b;
    }
};

int16_t toInt16 (float x, Dither& d)
{
    const float v = std::round (x * 32767.0f + d.next());
    return (int16_t) std::max (-32768.0f, std::min (32767.0f, v));
}
} // namespace

std::vector<uint8_t> encodeWav (const StereoBuffer& a, int bits)
{
    bits = bits == 16 ? 16 : 24;
    const uint32_t bytesPer = (uint32_t) bits / 8;
    const uint32_t n = (uint32_t) a.size();
    const uint32_t dataBytes = n * 2 * bytesPer;
    const uint32_t rate = (uint32_t) std::lround (a.sampleRate);
    std::vector<uint8_t> o;
    o.reserve (44 + dataBytes);
    o.insert (o.end(), { 'R', 'I', 'F', 'F' });
    le32 (o, 36 + dataBytes);
    o.insert (o.end(), { 'W', 'A', 'V', 'E', 'f', 'm', 't', ' ' });
    le32 (o, 16);
    le16 (o, 1);
    le16 (o, 2);
    le32 (o, rate);
    le32 (o, rate * 2 * bytesPer);
    le16 (o, (uint16_t) (2 * bytesPer));
    le16 (o, (uint16_t) bits);
    o.insert (o.end(), { 'd', 'a', 't', 'a' });
    le32 (o, dataBytes);
    Dither d;
    for (uint32_t i = 0; i < n; ++i)
        for (int c = 0; c < 2; ++c)
        {
            const float x = std::max (-1.0f, std::min (1.0f, (c ? a.right : a.left)[i]));
            if (bits == 16)
                le16 (o, (uint16_t) toInt16 (x, d));
            else
            {
                const int32_t v = (int32_t) std::lround ((double) x * 8388607.0);
                o.push_back ((uint8_t) v); o.push_back ((uint8_t) (v >> 8)); o.push_back ((uint8_t) (v >> 16));
            }
        }
    return o;
}

bool writeWav (const std::string& path, const StereoBuffer& audio, int bits)
{
    return writeBinaryFile (path, encodeWav (audio, bits));
}

bool encodeMp3 (const StereoBuffer& a, int kbps, std::vector<uint8_t>& out, std::string& error)
{
    out.clear();
    const int rate = (int) std::lround (a.sampleRate);
    if (shine_check_config (rate, kbps) < 0)
    {
        error = "MP3 needs a 32, 44.1 or 48 kHz sample rate and a standard bitrate";
        return false;
    }
    shine_config_t cfg;
    shine_set_config_mpeg_defaults (&cfg.mpeg);
    cfg.wave.channels = 2;
    cfg.wave.samplerate = rate;
    cfg.mpeg.mode = SHINE_JOINT_STEREO;
    cfg.mpeg.bitrate = kbps;
    cfg.mpeg.quality = SHINE_QUALITY_MAX;
    shine_t enc = shine_initialise (&cfg);
    if (! enc) { error = "the MP3 encoder could not start"; return false; }

    int written = 0;
    unsigned char* data = shine_info_frame (enc, nullptr, 0, &written);
    const size_t infoSize = written > 0 ? (size_t) written : 0;
    if (written > 0) out.insert (out.end(), data, data + written);

    const int per = shine_samples_per_pass (enc);
    std::vector<int16_t> inter ((size_t) per * 2);
    Dither d;
    const size_t n = a.size();
    for (size_t pos = 0; pos < n; pos += (size_t) per)
    {
        for (int i = 0; i < per; ++i)
        {
            const size_t k = pos + (size_t) i;
            inter[(size_t) i * 2] = k < n ? toInt16 (a.left[k], d) : 0;
            inter[(size_t) i * 2 + 1] = k < n ? toInt16 (a.right[k], d) : 0;
        }
        data = shine_encode_buffer_interleaved (enc, inter.data(), &written);
        if (written < 0) { shine_close (enc); error = "the MP3 encoder failed"; return false; }
        out.insert (out.end(), data, data + written);
    }
    data = shine_flush (enc, &written);
    if (written > 0) out.insert (out.end(), data, data + written);

    // the complete info frame (delay, length, padding) over the first one
    data = shine_info_frame (enc, nullptr, (long) n, &written);
    if (written > 0 && (size_t) written == infoSize) std::memcpy (out.data(), data, (size_t) written);
    shine_close (enc);
    return true;
}

bool writeMp3 (const std::string& path, const StereoBuffer& audio, int kbps, std::string& error)
{
    std::vector<uint8_t> bytes;
    if (! encodeMp3 (audio, kbps, bytes, error)) return false;
    if (! writeBinaryFile (path, bytes)) { error = "cannot write " + path; return false; }
    return true;
}

} // namespace bard
