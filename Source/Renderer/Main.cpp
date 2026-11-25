// bardrender - renders a MIDI file through the Bardbarian Orchestra engine to a WAV file.
//
//   bardrender --midi cue.mid --out mix.wav [--loops N] [--loop-ready] [--tail SEC]
//              [--solo horns|trumpets|lowbrass|timpani] [--preset "Name"]
//              [--rate 48000] [--bits 24]
//
//   --loops N      play the MIDI N times back-to-back (seamless, sample-accurate)
//   --loop-ready   render the middle pass of three, so the previous pass's reverb and
//                  timpani tails wrap into the start: the file loops seamlessly as a game asset
//   --tail SEC     extra seconds after the last pass (ignored with --loop-ready)

#include "OrchestraEngine.h"

#include <juce_audio_basics/juce_audio_basics.h>
#include <juce_audio_formats/juce_audio_formats.h>

#include <algorithm>
#include <cmath>
#include <iostream>
#include <vector>

namespace
{
struct TimedEvent
{
    double seconds;
    uint8_t status, d1, d2;
    int order;
};

int fail (const juce::String& msg)
{
    std::cerr << "bardrender: " << msg << std::endl;
    return 1;
}
} // namespace

int main (int argc, char* argv[])
{
    juce::String midiPath, outPath, solo, presetName = "Conan-Style Full Orchestra";
    int loops = 1, bits = 24;
    double rate = 48000.0, tail = 3.0;
    bool loopReady = false, noLimit = false;

    for (int i = 1; i < argc; ++i)
    {
        const juce::String a (argv[i]);
        auto next = [&] { return i + 1 < argc ? juce::String (argv[++i]) : juce::String(); };
        if (a == "--midi") midiPath = next();
        else if (a == "--out") outPath = next();
        else if (a == "--loops") loops = std::max (1, next().getIntValue());
        else if (a == "--loop-ready") loopReady = true;
        else if (a == "--no-limit") noLimit = true;
        else if (a == "--tail") tail = std::max (0.0, next().getDoubleValue());
        else if (a == "--solo") solo = next().toLowerCase();
        else if (a == "--preset") presetName = next();
        else if (a == "--rate") rate = next().getDoubleValue();
        else if (a == "--bits") bits = next().getIntValue();
        else return fail ("unknown option " + a);
    }
    if (midiPath.isEmpty() || outPath.isEmpty())
        return fail ("usage: bardrender --midi in.mid --out out.wav [--loops N] [--loop-ready] [--tail S] [--solo horns|trumpets|lowbrass|timpani] [--preset NAME]");

    // ---------------- read MIDI ----------------
    juce::File midiFile = juce::File::getCurrentWorkingDirectory().getChildFile (midiPath);
    juce::FileInputStream in (midiFile);
    if (! in.openedOk()) return fail ("cannot open " + midiPath);
    juce::MidiFile mf;
    if (! mf.readFrom (in)) return fail ("not a valid MIDI file: " + midiPath);

    const int ppq = mf.getTimeFormat();
    if (ppq <= 0) return fail ("SMPTE time format is not supported");

    // loop length = last event tick rounded up to a whole 4/4 bar (end-of-track of the cue)
    double lastTick = 0;
    for (int t = 0; t < mf.getNumTracks(); ++t)
        lastTick = std::max (lastTick, mf.getTrack (t)->getEndTime());
    const double barTicks = 4.0 * ppq;
    const double loopTicks = std::ceil (lastTick / barTicks - 1e-9) * barTicks;

    mf.convertTimestampTicksToSeconds();
    // seconds per tick from the (constant) tempo map: compare a known event
    double tempoSecPerQuarter = 0.5;
    {
        juce::MidiMessageSequence tempos;
        mf.findAllTempoEvents (tempos);
        if (tempos.getNumEvents() > 0) tempoSecPerQuarter = tempos.getEventPointer (0)->message.getTempoSecondsPerQuarterNote();
    }
    const double loopSeconds = loopTicks / ppq * tempoSecPerQuarter;

    std::vector<TimedEvent> evs;
    int order = 0;
    for (int t = 0; t < mf.getNumTracks(); ++t)
    {
        const auto* seq = mf.getTrack (t);
        for (int i = 0; i < seq->getNumEvents(); ++i)
        {
            const auto& m = seq->getEventPointer (i)->message;
            if (m.isMetaEvent() || m.isSysEx() || m.getRawDataSize() > 3) continue;
            const auto* d = m.getRawData();
            evs.push_back ({ m.getTimeStamp(), d[0], m.getRawDataSize() > 1 ? d[1] : (uint8_t) 0,
                             m.getRawDataSize() > 2 ? d[2] : (uint8_t) 0, order++ });
        }
    }
    std::stable_sort (evs.begin(), evs.end(), [] (const TimedEvent& a, const TimedEvent& b) {
        if (a.seconds != b.seconds) return a.seconds < b.seconds;
        // note-offs before note-ons at the same instant
        auto rank = [] (const TimedEvent& e) {
            const int ty = e.status & 0xF0;
            if (ty == 0x80 || (ty == 0x90 && e.d2 == 0)) return 0;
            if (ty == 0xB0 || ty == 0xC0) return 1;
            return 2;
        };
        return rank (a) < rank (b);
    });

    // ---------------- engine ----------------
    bard::OrchestraEngine engine;
    const int block = 512;
    engine.prepare (rate, block);

    const bard::Preset* preset = nullptr;
    for (const auto& p : bard::factoryPresets())
        if (juce::String (p.name).equalsIgnoreCase (presetName)) preset = &p;
    if (! preset) return fail ("unknown preset: " + presetName);
    for (int i = 0; i < bard::NumInstruments; ++i) engine.setInstrumentParams (i, preset->inst[(size_t) i]);
    engine.setGlobalParams (preset->global);

    uint32_t mask = 0x1F;
    if (solo == "horns") mask = 1u << bard::Horns;
    else if (solo == "trumpets") mask = 1u << bard::Trumpets;
    else if (solo == "lowbrass") mask = (1u << bard::Trombones) | (1u << bard::Tuba);
    else if (solo == "timpani") mask = 1u << bard::Timpani;
    else if (solo.isNotEmpty()) return fail ("unknown solo target: " + solo);
    engine.setInstrumentMask (mask);
    engine.setLimiterBypassed (noLimit);
    engine.reset();

    // loop-ready: warm-up pass, kept pass, and a third pass so the limiter look-ahead
    // sees the next downbeat exactly as it would when the game repeats the file
    const int passes = loopReady ? 3 : loops;
    const int latency = engine.getLatencySamples();
    const int64_t passSamples = (int64_t) std::llround (loopSeconds * rate);
    const int64_t musicEnd = (int64_t) std::llround ((loopReady ? 2 : passes) * loopSeconds * rate);
    const int64_t outStart = loopReady ? passSamples : 0;
    const int64_t outEnd = loopReady ? musicEnd : musicEnd + (int64_t) std::llround (tail * rate);
    const int64_t total = outEnd + latency;

    // schedule all events in absolute samples
    std::vector<bard::MidiEvent> all;
    std::vector<int64_t> allPos;
    for (int p = 0; p < passes; ++p)
        for (const auto& e : evs)
        {
            const int64_t pos = (int64_t) std::llround ((p * loopSeconds + e.seconds) * rate);
            allPos.push_back (pos);
            all.push_back ({ 0, e.status, e.d1, e.d2 });
        }

    juce::AudioBuffer<float> out (2, (int) (outEnd - outStart));
    out.clear();
    std::vector<float> L ((size_t) block), R ((size_t) block);
    std::vector<bard::MidiEvent> blockEvents;
    size_t ei = 0;
    for (int64_t pos = 0; pos < total; pos += block)
    {
        const int n = (int) std::min<int64_t> (block, total - pos);
        blockEvents.clear();
        while (ei < all.size() && allPos[ei] < pos + n)
        {
            auto ev = all[ei];
            ev.sampleOffset = (int) std::max<int64_t> (0, allPos[ei] - pos);
            blockEvents.push_back (ev);
            ++ei;
        }
        engine.process (L.data(), R.data(), n, blockEvents.data(), (int) blockEvents.size());
        for (int i = 0; i < n; ++i)
        {
            const int64_t o = pos + i - latency - outStart; // compensate limiter look-ahead
            if (o >= 0 && o < out.getNumSamples())
            {
                out.setSample (0, (int) o, L[(size_t) i]);
                out.setSample (1, (int) o, R[(size_t) i]);
            }
        }
    }

    if (! loopReady && tail > 0.0)
    {
        // gentle fade over the last second of the tail
        const int fadeLen = (int) std::min<int64_t> ((int64_t) rate, outEnd - musicEnd);
        const int startFade = out.getNumSamples() - fadeLen;
        if (fadeLen > 0)
            for (int c = 0; c < 2; ++c)
                out.applyGainRamp (c, startFade, fadeLen, 1.0f, 0.0f);
    }

    // ---------------- write WAV ----------------
    juce::File outFile = juce::File::getCurrentWorkingDirectory().getChildFile (outPath);
    outFile.deleteFile();
    juce::WavAudioFormat wav;
    std::unique_ptr<juce::OutputStream> os (outFile.createOutputStream());
    if (! os) return fail ("cannot write " + outPath);
    std::unique_ptr<juce::AudioFormatWriter> writer (wav.createWriterFor (os.get(), rate, 2, bits, {}, 0));
    if (! writer) return fail ("cannot create WAV writer");
    os.release();
    writer->writeFromAudioSampleBuffer (out, 0, out.getNumSamples());
    writer.reset();

    float peak = std::max (out.getMagnitude (0, 0, out.getNumSamples()), out.getMagnitude (1, 0, out.getNumSamples()));
    std::cout << "rendered " << outPath << ": " << out.getNumSamples() << " samples ("
              << out.getNumSamples() / rate << " s), loop " << loopSeconds << " s, peak "
              << juce::Decibels::gainToDecibels (peak) << " dBFS" << std::endl;
    return 0;
}
