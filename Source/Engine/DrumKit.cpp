#include "DrumKit.h"

namespace arp
{
DrumKit::DrumKit()
{
    engine.setInputRouting (-1);   // multitimbral: channel 10 = percussion
}

void DrumKit::prepare (double sampleRate, int blockSize)
{
    maxBlock = juce::jmax (16, blockSize);
    sr = sampleRate;
    idleSamples = 1 << 30;
    engine.prepare (sampleRate, maxBlock);
    engine.setInputRouting (-1);
    engine.setInstrumentMask (1u << bard::Percussion);
    const auto& hall = bard::factoryPresets().front();   // "Bronze Age Hall"
    for (int i = 0; i < bard::NumInstruments; ++i) engine.setInstrumentParams (i, hall.inst[(size_t) i]);
    auto g = hall.global;
    g.masterDb = juce::jlimit (-24.0f, 6.0f, g.masterDb + 1.0f);
    engine.setGlobalParams (g);
    events.clear();
    events.reserve (1024);
    l.assign ((size_t) maxBlock, 0.0f);
    r.assign ((size_t) maxBlock, 0.0f);
}

void DrumKit::allNotesOff() { engine.allNotesOff(); }

void DrumKit::render (juce::AudioBuffer<float>& out, const juce::MidiBuffer& midi, int start, int numSamples)
{
    if ((int) l.size() < maxBlock || (int) r.size() < maxBlock) return;   // not prepared yet
    bool any = false;
    for (const auto meta : midi)
    {
        const int pos = meta.samplePosition - start;
        if (pos >= numSamples) break;
        if (pos >= 0 && meta.getMessage().getChannel() == channel) { any = true; break; }
    }
    if (any) idleSamples = 0;
    else if (idleSamples > (int) (sr * 12.0)) return;   // nothing played for 12 s: no tails left, save the CPU
    else idleSamples += numSamples;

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
            const auto m = meta.getMessage();
            if (m.getChannel() != channel) continue;
            const int off = juce::jlimit (0, n - 1, pos - done);
            const uint8_t ch = (uint8_t) (channel - 1);
            if (events.size() >= events.capacity()) continue;   // never allocate on the audio thread
            if (m.isNoteOn())                         events.push_back ({ off, (uint8_t) (0x90 | ch), (uint8_t) m.getNoteNumber(), (uint8_t) juce::jlimit (1, 127, (int) m.getVelocity()) });
            else if (m.isNoteOff())                   events.push_back ({ off, (uint8_t) (0x80 | ch), (uint8_t) m.getNoteNumber(), 0 });
            else if (m.isAllNotesOff() || m.isAllSoundOff()) events.push_back ({ off, (uint8_t) (0xB0 | ch), 123, 0 });
        }
        engine.process (l.data(), r.data(), n, events.data(), (int) events.size());
        out.addFrom (0, start + done, l.data(), n);
        if (out.getNumChannels() > 1) out.addFrom (1, start + done, r.data(), n);
        done += n;
    }
}
} // namespace arp
