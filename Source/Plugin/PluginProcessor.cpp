#include "PluginProcessor.h"
#include "PluginEditor.h"

#include <algorithm>
#include <cmath>

using namespace juce;

String BardbarianProcessor::paramId (int instrument, const char* suffix)
{
    return String (bard::instrumentId (instrument)) + "_" + suffix;
}

AudioProcessorValueTreeState::ParameterLayout BardbarianProcessor::createLayout()
{
    AudioProcessorValueTreeState::ParameterLayout layout;
    const auto& def = bard::factoryPresets().front();

    for (int i = 0; i < bard::NumInstruments; ++i)
    {
        const String name (bard::instrumentName (i));
        const auto& d = def.inst[(size_t) i];
        auto group = std::make_unique<AudioProcessorParameterGroup> (bard::instrumentId (i), name, " | ");
        group->addChild (std::make_unique<AudioParameterFloat> (ParameterID { paramId (i, "level"), 1 }, name + " Level",
                                                                NormalisableRange<float> (-60.0f, 6.0f, 0.1f, 2.5f), d.levelDb,
                                                                AudioParameterFloatAttributes().withLabel ("dB")));
        group->addChild (std::make_unique<AudioParameterFloat> (ParameterID { paramId (i, "pan"), 1 }, name + " Pan",
                                                                NormalisableRange<float> (-1.0f, 1.0f, 0.01f), d.pan));
        group->addChild (std::make_unique<AudioParameterFloat> (ParameterID { paramId (i, "bright"), 1 }, name + " Brightness",
                                                                NormalisableRange<float> (0.0f, 1.0f, 0.001f), d.brightness));
        group->addChild (std::make_unique<AudioParameterFloat> (ParameterID { paramId (i, "attack"), 1 }, name + " Attack",
                                                                NormalisableRange<float> (0.0f, 1.0f, 0.001f), d.attack));
        group->addChild (std::make_unique<AudioParameterFloat> (ParameterID { paramId (i, "release"), 1 }, name + " Release",
                                                                NormalisableRange<float> (0.0f, 1.0f, 0.001f), d.release));
        layout.add (std::move (group));
    }

    layout.add (std::make_unique<AudioParameterFloat> (ParameterID { "reverb_size", 1 }, "Reverb Size",
                                                       NormalisableRange<float> (0.0f, 1.0f, 0.001f), def.global.reverbSize));
    layout.add (std::make_unique<AudioParameterFloat> (ParameterID { "reverb_mix", 1 }, "Reverb Wet/Dry",
                                                       NormalisableRange<float> (0.0f, 1.0f, 0.001f), def.global.reverbMix));
    layout.add (std::make_unique<AudioParameterFloat> (ParameterID { "master", 1 }, "Master",
                                                       NormalisableRange<float> (-24.0f, 6.0f, 0.1f), def.global.masterDb,
                                                       AudioParameterFloatAttributes().withLabel ("dB")));
    return layout;
}

BardbarianProcessor::BardbarianProcessor()
    : AudioProcessor (BusesProperties().withOutput ("Output", AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "BardbarianState", createLayout())
{
    for (int i = 0; i < bard::NumInstruments; ++i)
    {
        instPtrs[i].level = apvts.getRawParameterValue (paramId (i, "level"));
        instPtrs[i].pan = apvts.getRawParameterValue (paramId (i, "pan"));
        instPtrs[i].bright = apvts.getRawParameterValue (paramId (i, "bright"));
        instPtrs[i].attack = apvts.getRawParameterValue (paramId (i, "attack"));
        instPtrs[i].release = apvts.getRawParameterValue (paramId (i, "release"));
    }
    reverbSize = apvts.getRawParameterValue ("reverb_size");
    reverbMix = apvts.getRawParameterValue ("reverb_mix");
    master = apvts.getRawParameterValue ("master");
}

bool BardbarianProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    return layouts.getMainOutputChannelSet() == AudioChannelSet::stereo();
}

void BardbarianProcessor::prepareToPlay (double sampleRate, int samplesPerBlock)
{
    sr = sampleRate;
    engine.prepare (sampleRate, std::max (32, samplesPerBlock));
    pullParameters();
    setLatencySamples (engine.getLatencySamples());
    blockEvents.reserve (2048);
}

void BardbarianProcessor::pullParameters()
{
    for (int i = 0; i < bard::NumInstruments; ++i)
    {
        bard::InstrumentParams p;
        p.levelDb = instPtrs[i].level->load();
        p.pan = instPtrs[i].pan->load();
        p.brightness = instPtrs[i].bright->load();
        p.attack = instPtrs[i].attack->load();
        p.release = instPtrs[i].release->load();
        engine.setInstrumentParams (i, p);
    }
    engine.setGlobalParams ({ reverbSize->load(), reverbMix->load(), master->load() });
}

// ---------------------------------------------------------------------------
// MIDI file player
// ---------------------------------------------------------------------------
bool BardbarianProcessor::loadMidiFile (const File& file, String& error)
{
    FileInputStream in (file);
    if (! in.openedOk()) { error = "Cannot open file"; return false; }
    MidiFile mf;
    if (! mf.readFrom (in)) { error = "Not a valid MIDI file"; return false; }
    const int ppq = mf.getTimeFormat();
    if (ppq <= 0) { error = "SMPTE-timed MIDI files are not supported"; return false; }

    double lastTick = 0;
    for (int t = 0; t < mf.getNumTracks(); ++t)
        lastTick = std::max (lastTick, mf.getTrack (t)->getEndTime());
    const double barTicks = 4.0 * ppq;
    const double loopTicks = std::max (barTicks, std::ceil (lastTick / barTicks - 1e-9) * barTicks);

    // merge tracks into one tick-ordered sequence so the tempo map applies, then convert
    MidiMessageSequence merged;
    for (int t = 0; t < mf.getNumTracks(); ++t)
        merged.addSequence (*mf.getTrack (t), 0.0);
    merged.updateMatchedPairs();

    // tick -> seconds through the tempo map (supports tempo changes)
    MidiMessageSequence tempos;
    mf.findAllTempoEvents (tempos);
    auto ticksToSeconds = [&] (double tick) {
        double secs = 0, lastT = 0, spq = 0.5;
        for (int i = 0; i < tempos.getNumEvents(); ++i)
        {
            const auto& m = tempos.getEventPointer (i)->message;
            if (m.getTimeStamp() > tick) break;
            secs += (m.getTimeStamp() - lastT) / ppq * spq;
            lastT = m.getTimeStamp();
            spq = m.getTempoSecondsPerQuarterNote();
        }
        return secs + (tick - lastT) / ppq * spq;
    };

    std::vector<PlayerEvent> evs;
    for (int i = 0; i < merged.getNumEvents(); ++i)
    {
        const auto& m = merged.getEventPointer (i)->message;
        if (m.isMetaEvent() || m.isSysEx() || m.getRawDataSize() > 3) continue;
        const auto* d = m.getRawData();
        evs.push_back ({ ticksToSeconds (m.getTimeStamp()), d[0],
                         m.getRawDataSize() > 1 ? d[1] : (uint8_t) 0,
                         m.getRawDataSize() > 2 ? d[2] : (uint8_t) 0 });
    }
    std::stable_sort (evs.begin(), evs.end(), [] (const PlayerEvent& a, const PlayerEvent& b) {
        if (a.seconds != b.seconds) return a.seconds < b.seconds;
        auto rank = [] (const PlayerEvent& e) {
            const int ty = e.status & 0xF0;
            if (ty == 0x80 || (ty == 0x90 && e.d2 == 0)) return 0;
            if (ty == 0xB0 || ty == 0xC0) return 1;
            return 2;
        };
        return rank (a) < rank (b);
    });

    const double len = ticksToSeconds (loopTicks);
    stopPlayback();
    {
        const SpinLock::ScopedLockType sl (sequenceLock);
        sequence = std::move (evs);
        loopSeconds = len;
    }
    loopSecondsUi.store (len);
    loadedName = file.getFileName();
    return true;
}

void BardbarianProcessor::startPlayback()
{
    stopRequested.store (false);
    startRequested.store (true);
}

void BardbarianProcessor::stopPlayback()
{
    if (playing.load() || startRequested.load())
    {
        startRequested.store (false);
        stopRequested.store (true);
    }
}

double BardbarianProcessor::getPlaybackPositionSeconds() const
{
    return (double) playheadSamples.load() / sr;
}

void BardbarianProcessor::collectPlayerEvents (int numSamples)
{
    auto allOff = [this] (int offset) {
        for (uint8_t ch = 0; ch < bard::NumInstruments; ++ch)
            blockEvents.push_back ({ offset, (uint8_t) (0xB0 | ch), 123, 0 });
    };

    if (stopRequested.exchange (false))
    {
        if (playing.load()) allOff (0);
        playing.store (false);
    }
    if (startRequested.exchange (false))
    {
        if (playing.load()) allOff (0);
        playheadSamples.store (0);
        passStart = 0;
        passIndex = 0;
        nextEvent = 0;
        playing.store (true);
    }
    if (! playing.load()) return;

    const SpinLock::ScopedTryLockType sl (sequenceLock);
    if (! sl.isLocked() || sequence.empty() || loopSeconds <= 0.0) return;

    const int64_t pos = playheadSamples.load();
    const int64_t end = pos + numSamples;
    for (;;)
    {
        while (nextEvent < sequence.size())
        {
            const auto& e = sequence[nextEvent];
            const int64_t s = (int64_t) std::llround ((passIndex * loopSeconds + e.seconds) * sr);
            if (s >= end) break;
            blockEvents.push_back ({ (int) std::clamp<int64_t> (s - pos, 0, numSamples - 1), e.status, e.d1, e.d2 });
            ++nextEvent;
        }
        if (nextEvent < sequence.size()) break;

        const int64_t passEnd = (int64_t) std::llround ((passIndex + 1) * loopSeconds * sr);
        if (looping.load())
        {
            if (passEnd >= end) break;     // next pass starts in a later block
            ++passIndex;                   // next pass starts inside this block
            nextEvent = 0;
        }
        else
        {
            if (passEnd < end)
            {
                playing.store (false);
                break;
            }
            break;
        }
    }
    playheadSamples.store (end);
}

// ---------------------------------------------------------------------------
void BardbarianProcessor::processBlock (AudioBuffer<float>& buffer, MidiBuffer& midi)
{
    ScopedNoDenormals noDenormals;
    const int n = buffer.getNumSamples();
    pullParameters();

    blockEvents.clear();
    for (const auto meta : midi)
    {
        const auto m = meta.getMessage();
        if (m.getRawDataSize() > 3 || m.isSysEx() || m.isMetaEvent()) continue;
        const auto* d = m.getRawData();
        blockEvents.push_back ({ std::clamp (meta.samplePosition, 0, n - 1), d[0],
                                 m.getRawDataSize() > 1 ? d[1] : (uint8_t) 0,
                                 m.getRawDataSize() > 2 ? d[2] : (uint8_t) 0 });
    }
    collectPlayerEvents (n);
    std::stable_sort (blockEvents.begin(), blockEvents.end(),
                      [] (const bard::MidiEvent& a, const bard::MidiEvent& b) { return a.sampleOffset < b.sampleOffset; });

    float* L = buffer.getWritePointer (0);
    float* R = buffer.getNumChannels() > 1 ? buffer.getWritePointer (1) : L;
    if (L == R)
    {
        HeapBlock<float> tmp ((size_t) n);
        engine.process (L, tmp.get(), n, blockEvents.data(), (int) blockEvents.size());
    }
    else
    {
        engine.process (L, R, n, blockEvents.data(), (int) blockEvents.size());
    }
    for (int c = 2; c < buffer.getNumChannels(); ++c) buffer.clear (c, 0, n);
}

// ---------------------------------------------------------------------------
// Presets / programs
// ---------------------------------------------------------------------------
int BardbarianProcessor::getNumPrograms() { return (int) bard::factoryPresets().size(); }

const String BardbarianProcessor::getProgramName (int index)
{
    const auto& p = bard::factoryPresets();
    return (index >= 0 && index < (int) p.size()) ? String (p[(size_t) index].name) : String();
}

void BardbarianProcessor::setCurrentProgram (int index)
{
    const auto& p = bard::factoryPresets();
    if (index < 0 || index >= (int) p.size()) return;
    currentProgram = index;
    applyPreset (p[(size_t) index]);
}

void BardbarianProcessor::applyPreset (const bard::Preset& p)
{
    auto set = [this] (const String& id, float value) {
        if (auto* param = apvts.getParameter (id))
            param->setValueNotifyingHost (param->convertTo0to1 (value));
    };
    for (int i = 0; i < bard::NumInstruments; ++i)
    {
        const auto& ip = p.inst[(size_t) i];
        set (paramId (i, "level"), ip.levelDb);
        set (paramId (i, "pan"), ip.pan);
        set (paramId (i, "bright"), ip.brightness);
        set (paramId (i, "attack"), ip.attack);
        set (paramId (i, "release"), ip.release);
    }
    set ("reverb_size", p.global.reverbSize);
    set ("reverb_mix", p.global.reverbMix);
    set ("master", p.global.masterDb);
}

void BardbarianProcessor::getStateInformation (MemoryBlock& destData)
{
    auto state = apvts.copyState();
    state.setProperty ("program", currentProgram, nullptr);
    state.setProperty ("loop", looping.load(), nullptr);
    if (auto xml = state.createXml()) copyXmlToBinary (*xml, destData);
}

void BardbarianProcessor::setStateInformation (const void* data, int sizeInBytes)
{
    if (auto xml = getXmlFromBinary (data, sizeInBytes))
        if (xml->hasTagName (apvts.state.getType()))
        {
            auto tree = ValueTree::fromXml (*xml);
            currentProgram = tree.getProperty ("program", 0);
            looping.store ((bool) tree.getProperty ("loop", true));
            apvts.replaceState (tree);
        }
}

AudioProcessorEditor* BardbarianProcessor::createEditor() { return new BardbarianEditor (*this); }

AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new BardbarianProcessor(); }
