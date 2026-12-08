#include "HybridSynth.h"

namespace arp
{
using P = ParamDesc<SynthParams>;

juce::StringArray SynthParams::instrumentNames()
{
    juce::StringArray s;
    for (int i = 0; i < bard::NumInstruments; ++i) s.add (bard::instrumentName (i));
    return s;
}

juce::StringArray SynthParams::layerNames()
{
    juce::StringArray s { "None" };
    s.addArray (instrumentNames());
    return s;
}

juce::StringArray SynthParams::hallNames()
{
    juce::StringArray s;
    for (auto& p : bard::factoryPresets()) s.add (p.name);
    return s;
}

const std::vector<P>& SynthParams::descriptors()
{
    static const std::vector<P> d = []
    {
        const auto inst = instrumentNames(), layer = layerNames(), halls = hallNames();
        return std::vector<P> {
            { "s_inst1",    "Layer 1",        0, (float) inst.size() - 1, 0, 0, inst, false, &SynthParams::inst1 },
            { "s_oct1",     "Layer 1 Octave", -2, 2, 0, 0, {}, false, &SynthParams::oct1, " oct" },
            { "s_inst2",    "Layer 2",        0, (float) layer.size() - 1, 0, 0, layer, false, &SynthParams::inst2 },
            { "s_oct2",     "Layer 2 Octave", -2, 2, 0, 0, {}, false, &SynthParams::oct2, " oct" },
            { "s_mix2",     "Layer 2 Level",  -24, 6, 0, 0, {}, false, &SynthParams::mix2, " dB" },
            { "s_inst3",    "Layer 3",        0, (float) layer.size() - 1, 0, 0, layer, false, &SynthParams::inst3 },
            { "s_oct3",     "Layer 3 Octave", -2, 2, 0, 0, {}, false, &SynthParams::oct3, " oct" },
            { "s_mix3",     "Layer 3 Level",  -24, 6, 0, 0, {}, false, &SynthParams::mix3, " dB" },
            { "s_hall",     "Hall Preset",    0, (float) halls.size() - 1, 0, 0, halls, false, &SynthParams::hall },
            { "s_bright",   "Brightness",     0, 1, 0.5f, 0, {}, false, &SynthParams::brightness },
            { "s_attack",   "Attack",         0, 1, 0.5f, 0, {}, false, &SynthParams::attack },
            { "s_release",  "Release",        0, 1, 0.5f, 0, {}, false, &SynthParams::release },
            { "s_ensemble", "Ensemble",       0, 1, 0.5f, 0, {}, false, &SynthParams::ensemble },
            { "s_drive",    "Drive",          0, 1, 0.5f, 0, {}, false, &SynthParams::drive },
            { "s_vibrato",  "Vibrato",        0, 1, 0.5f, 0, {}, false, &SynthParams::vibrato },
            { "s_tone",     "Tone",           0, 1, 0.5f, 0, {}, false, &SynthParams::tone },
            { "s_marcato",  "Marcato",        0, 1, 0.5f, 0, {}, false, &SynthParams::marcato },
            { "s_pan",      "Pan",            -1, 1, 0, 0, {}, false, &SynthParams::pan },
            { "s_width",    "Seating Width",  0, 1.5f, 1, 0, {}, false, &SynthParams::width },
            { "s_hallSize", "Hall Size",      0, 1, 0.72f, 0, {}, false, &SynthParams::hallSize },
            { "s_hallMix",  "Hall Mix",       0, 1, 0.28f, 0, {}, false, &SynthParams::hallMix },
            { "s_level",    "Section Level",  -36, 6, -3, 0, {}, false, &SynthParams::level, " dB" },
        };
    }();
    return d;
}

juce::String SynthParams::describe() const
{
    auto layerText = [] (int inst, int oct)
    {
        juce::String s = bard::instrumentName (inst);
        if (oct != 0) s << " (" << (oct > 0 ? "+" : "") << oct << ")";
        return s;
    };
    juce::String s = layerText ((int) inst1, (int) std::round (oct1));
    if ((int) inst2 > 0) s << " + " << layerText ((int) inst2 - 1, (int) std::round (oct2));
    if ((int) inst3 > 0) s << " + " << layerText ((int) inst3 - 1, (int) std::round (oct3));
    return s;
}

// ============================================================================
HybridSynth::HybridSynth()
{
    for (auto& layer : sounding) layer.fill (-1);
    engine.setInputRouting (-1);   // multitimbral: channel n = instrument n - 1
}

void HybridSynth::prepare (double sampleRate, int blockSize)
{
    maxBlock = juce::jmax (16, blockSize);
    engine.prepare (sampleRate, maxBlock);
    events.reserve (4096);
    l.assign ((size_t) maxBlock, 0.0f);
    r.assign ((size_t) maxBlock, 0.0f);
    for (auto& layer : sounding) layer.fill (-1);
    dirty = true;
}

int HybridSynth::drumForPitch (int p)
{
    using namespace bard::perc;
    if (p <= 38) return GranCassa;
    if (p <= 42) return TomLow;
    if (p <= 45) return TomLowMid;
    if (p <= 48) return TomMid;
    if (p <= 51) return TenorDrum;
    if (p <= 54) return TomHigh;
    if (p <= 58) return Snare;
    if (p <= 62) return SnareAccent;
    if (p <= 68) return AnvilLow;
    return AnvilHigh;
}

void HybridSynth::applyParams()
{
    const auto& presets = bard::factoryPresets();
    const auto& hall = presets[(size_t) juce::jlimit (0, (int) presets.size() - 1, (int) std::round (params.hall))];

    // level offset for each instrument used as a layer (max if used twice)
    std::array<float, bard::NumInstruments> layerDb;
    layerDb.fill (-100.0f);
    layerDb[(size_t) juce::jlimit (0, bard::NumInstruments - 1, (int) params.inst1)] = 0.0f;
    if ((int) params.inst2 > 0) { auto& v = layerDb[(size_t) juce::jlimit (0, 10, (int) params.inst2 - 1)]; v = juce::jmax (v, params.mix2); }
    if ((int) params.inst3 > 0) { auto& v = layerDb[(size_t) juce::jlimit (0, 10, (int) params.inst3 - 1)]; v = juce::jmax (v, params.mix3); }

    auto bend = [] (float base, float knob) { return juce::jlimit (0.0f, 1.0f, base + (knob - 0.5f)); };
    for (int i = 0; i < bard::NumInstruments; ++i)
    {
        auto p = hall.inst[(size_t) i];
        p.levelDb = p.levelDb + (layerDb[(size_t) i] > -99.0f ? layerDb[(size_t) i] : 0.0f);
        p.brightness = bend (p.brightness, params.brightness);
        p.attack = bend (p.attack, params.attack);
        p.release = bend (p.release, params.release);
        p.ensemble = bend (p.ensemble, params.ensemble);
        p.drive = bend (p.drive, params.drive);
        p.vibrato = bend (p.vibrato, params.vibrato);
        p.tone = bend (p.tone, params.tone);
        p.pan = juce::jlimit (-1.0f, 1.0f, p.pan * params.width + params.pan);
        engine.setInstrumentParams (i, p);
    }
    bard::GlobalParams g = hall.global;
    g.reverbSize = params.hallSize;
    g.reverbMix = params.hallMix;
    g.masterDb = juce::jlimit (-24.0f, 6.0f, hall.global.masterDb + 3.0f + params.level);
    engine.setGlobalParams (g);
    applied = params;
    dirty = false;
}

void HybridSynth::routeNote (int offset, bool on, int pitch, int velocity)
{
    const int insts[3] = { juce::jlimit (0, 10, (int) applied.inst1), (int) applied.inst2 - 1, (int) applied.inst3 - 1 };
    const int octs[3] = { (int) std::round (applied.oct1), (int) std::round (applied.oct2), (int) std::round (applied.oct3) };
    for (int k = 0; k < 3; ++k)
    {
        auto& slot = sounding[(size_t) k][(size_t) pitch];
        if (on)
        {
            if (insts[k] < 0) continue;
            int p = pitch + 12 * octs[k];
            if (insts[k] == bard::Percussion) p = drumForPitch (p);
            if (p < 0 || p > 127) continue;
            if (slot >= 0) events.push_back ({ offset, (uint8_t) (0x80 | (slot >> 8)), (uint8_t) (slot & 0x7f), 0 });
            events.push_back ({ offset, (uint8_t) (0x90 | insts[k]), (uint8_t) p, (uint8_t) velocity });
            slot = (insts[k] << 8) | p;
        }
        else if (slot >= 0)
        {
            events.push_back ({ offset, (uint8_t) (0x80 | (slot >> 8)), (uint8_t) (slot & 0x7f), 0 });
            slot = -1;
        }
    }
}

void HybridSynth::allNotesOff (int, bool)
{
    engine.allNotesOff();
    for (auto& layer : sounding) layer.fill (-1);
}

void HybridSynth::renderNextBlock (juce::AudioBuffer<float>& out, const juce::MidiBuffer& midi, int start, int numSamples)
{
    if (dirty || std::memcmp (&params, &applied, sizeof (SynthParams)) != 0) applyParams();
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
            const int off = juce::jlimit (0, n - 1, pos - done);
            const auto m = meta.getMessage();
            if (m.getChannel() == 10 && (m.isNoteOnOrOff())) continue;   // channel 10 = the drum track (DrumKit)
            if (m.isNoteOn())
            {
                const float push = 0.75f + applied.marcato * 0.5f;
                const int v = juce::jlimit (1, 127, (int) std::round (m.getVelocity() * push));
                routeNote (off, true, m.getNoteNumber(), v);
            }
            else if (m.isNoteOff()) routeNote (off, false, m.getNoteNumber(), 0);
            else if (m.isAllNotesOff() || m.isAllSoundOff())
            {
                for (int i = 0; i < bard::NumInstruments; ++i) events.push_back ({ off, (uint8_t) (0xB0 | i), 123, 0 });
                for (auto& layer : sounding) layer.fill (-1);
            }
            else if (m.isController() || m.isPitchWheel())
            {
                const auto* raw = m.getRawData();
                const int insts[3] = { (int) applied.inst1, (int) applied.inst2 - 1, (int) applied.inst3 - 1 };
                for (int k = 0; k < 3; ++k)
                    if (insts[k] >= 0 && (k == 0 || insts[k] != insts[0]))
                        events.push_back ({ off, (uint8_t) ((raw[0] & 0xF0) | insts[k]), raw[1], m.getRawDataSize() > 2 ? raw[2] : (uint8_t) 0 });
            }
        }
        std::stable_sort (events.begin(), events.end(), [] (const bard::MidiEvent& a, const bard::MidiEvent& b) { return a.sampleOffset < b.sampleOffset; });
        engine.process (l.data(), r.data(), n, events.data(), (int) events.size());
        out.addFrom (0, start + done, l.data(), n);
        if (out.getNumChannels() > 1) out.addFrom (1, start + done, r.data(), n);
        done += n;
    }
}
} // namespace arp
