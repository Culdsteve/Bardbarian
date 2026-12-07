#include "PartsSynth.h"
#include "Orchestrator.h"

namespace arp
{
PartsSynth::PartsSynth()
{
    engine.setInputRouting (-1);
    engine.setPerformanceMode (true);
    cc1.fill (1.0f);
    held.reserve (32);
}

void PartsSynth::prepare (double sampleRate, int blockSize)
{
    sr = sampleRate > 0 ? sampleRate : 44100.0;
    maxBlock = juce::jmax (16, juce::jmin (blockSize, 256));   // short chunks keep roll timing tight
    engine.prepare (sr, maxBlock);
    engine.setPerformanceMode (true);
    events.reserve (4096);
    l.assign ((size_t) maxBlock, 0.0f);
    r.assign ((size_t) maxBlock, 0.0f);
    held.clear();
    cc1.fill (1.0f);
    applied = {};
}

void PartsSynth::setVoicing (int hallPreset, float hallSize, float hallMix, float levelDb)
{
    wanted = { hallPreset, hallSize, hallMix, levelDb };
}

void PartsSynth::applyVoicing()
{
    const auto& presets = bard::factoryPresets();
    const auto& hall = presets[(size_t) juce::jlimit (0, (int) presets.size() - 1, wanted.hall)];
    // balance of the sections against each other (short articulations and the soloistic winds need a lift)
    std::array<float, bard::NumInstruments> trim {};
    trim[bard::HighStrings] = 2.0f; trim[bard::LowStrings] = 1.0f;
    trim[bard::Flute] = 4.0f;       trim[bard::Oboe] = 3.0f;
    trim[bard::Horns] = -1.0f;      trim[bard::Trumpets] = -1.5f; trim[bard::Trombones] = -2.0f; trim[bard::Tuba] = -1.0f;
    trim[bard::Timpani] = 3.0f;     trim[bard::Percussion] = 4.0f;
    for (int i = 0; i < bard::NumInstruments; ++i)
    {
        auto ip = hall.inst[(size_t) i];
        ip.levelDb += trim[(size_t) i];
        engine.setInstrumentParams (i, ip);
    }
    bard::GlobalParams g = hall.global;
    g.reverbSize = juce::jlimit (0.0f, 1.0f, wanted.size);
    g.reverbMix = juce::jlimit (0.0f, 1.0f, wanted.mix);
    g.masterDb = juce::jlimit (-24.0f, 6.0f, hall.global.masterDb + 3.0f + wanted.level);
    engine.setGlobalParams (g);
    applied = wanted;
}

void PartsSynth::allNotesOff()
{
    engine.allNotesOff();
    held.clear();
    cc1.fill (1.0f);
}

void PartsSynth::handle (int off, const juce::MidiMessage& m)
{
    const int inst = Orchestrator::instrumentForChannel (m.getChannel());
    if (inst < 0) return;
    const auto st = (uint8_t) inst;
    if (m.isNoteOn())
    {
        events.push_back ({ off, (uint8_t) (0x90 | st), (uint8_t) m.getNoteNumber(), m.getVelocity() });
        if (Orchestrator::isDrum (inst))
        {
            for (auto& h : held) if (h.inst == inst && h.pitch == m.getNoteNumber()) { h = { inst, h.pitch, 0, 0, 0 }; return; }
            held.push_back ({ inst, m.getNoteNumber(), -off, -off, 0 });
        }
    }
    else if (m.isNoteOff())
    {
        events.push_back ({ off, (uint8_t) (0x80 | st), (uint8_t) m.getNoteNumber(), 0 });
        held.erase (std::remove_if (held.begin(), held.end(), [&] (const Held& h) { return h.inst == inst && h.pitch == m.getNoteNumber(); }), held.end());
    }
    else if (m.isAllNotesOff() || m.isAllSoundOff())
    {
        events.push_back ({ off, (uint8_t) (0xB0 | st), 123, 0 });
        held.erase (std::remove_if (held.begin(), held.end(), [&] (const Held& h) { return h.inst == inst; }), held.end());
    }
    else if (m.isController() || m.isPitchWheel())
    {
        const auto* raw = m.getRawData();
        if (m.isController() && m.getControllerNumber() == 1) cc1[(size_t) inst] = (float) m.getControllerValue() / 127.0f;
        events.push_back ({ off, (uint8_t) ((raw[0] & 0xF0) | st), raw[1], m.getRawDataSize() > 2 ? raw[2] : (uint8_t) 0 });
    }
}

void PartsSynth::rolls (int chunkStart, int n)
{
    // re-strike held drum notes while CC1 is up (the "held note + CC1 swell" roll)
    const auto hold = (int64_t) (0.120 * sr);
    for (auto& h : held)
    {
        const float c = cc1[(size_t) h.inst];
        const double rate = h.inst == bard::Timpani ? 15.0 : (h.pitch == bard::perc::Snare || h.pitch == bard::perc::SnareAccent) ? 22.0
                          : h.pitch == bard::perc::Cymbal ? 12.0 : 16.0;
        const auto period = (int64_t) (sr / rate);
        int64_t pos = 0;
        while (pos < n)
        {
            const int64_t until = juce::jmin ((int64_t) n - pos, period - h.sinceHit);
            if (until > 0) { pos += until; h.heldFor += until; h.sinceHit += until; continue; }
            if (h.heldFor >= hold && c > 4.0f / 127.0f)
            {
                h.hand ^= 1;
                const int v = juce::jlimit (1, 127, (int) std::round (14.0 + 113.0 * std::pow (c, 1.1)) + (h.hand ? 4 : -4));
                events.push_back ({ chunkStart + (int) pos, (uint8_t) (0x90 | h.inst), (uint8_t) h.pitch, (uint8_t) v });
            }
            h.sinceHit = 0;
        }
    }
}

void PartsSynth::renderNextBlock (juce::AudioBuffer<float>& out, const juce::MidiBuffer& midi, int start, int numSamples)
{
    if (applied.hall != wanted.hall || applied.size != wanted.size || applied.mix != wanted.mix || applied.level != wanted.level)
        applyVoicing();
    int done = 0;
    auto it = midi.begin();
    while (done < numSamples)
    {
        const int n = juce::jmin (maxBlock, numSamples - done);
        events.clear();
        for (; it != midi.end(); ++it)
        {
            const auto meta = *it;
            const int pos = meta.samplePosition - start;
            if (pos >= done + n) break;
            handle (juce::jlimit (0, n - 1, pos - done), meta.getMessage());
        }
        rolls (0, n);
        std::stable_sort (events.begin(), events.end(), [] (const bard::MidiEvent& a, const bard::MidiEvent& b) { return a.sampleOffset < b.sampleOffset; });
        engine.process (l.data(), r.data(), n, events.data(), (int) events.size());
        out.addFrom (0, start + done, l.data(), n);
        if (out.getNumChannels() > 1) out.addFrom (1, start + done, r.data(), n);
        done += n;
    }
}
} // namespace arp
