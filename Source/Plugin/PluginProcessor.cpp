#include "PluginProcessor.h"
#include "PluginEditor.h"

#include <algorithm>
#include <cmath>

using namespace juce;

namespace
{
const char* kSuffix[9] = { "level", "pan", "bright", "attack", "release", "ensemble", "drive", "vibrato", "tone" };
const char* kCaption[9] = { "Level", "Pan", "Brightness", "Attack", "Release", "Ensemble", "Drive", "Vibrato", "Tone" };
} // namespace

// ---------------------------------------------------------------------------
double PlaySequence::secondsToQuarters (double s) const
{
    if (tempo.empty()) return 0.0;
    size_t i = 0;
    while (i + 1 < tempo.size() && tempo[i + 1].seconds <= s) ++i;
    return tempo[i].quarters + (s - tempo[i].seconds) * tempo[i].bpm / 60.0;
}

// ---------------------------------------------------------------------------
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
        const float defaults[9] = { d.levelDb, d.pan, d.brightness, d.attack, d.release, d.ensemble, d.drive, d.vibrato, d.tone };
        auto group = std::make_unique<AudioProcessorParameterGroup> (bard::instrumentId (i), name, " | ");
        for (int k = 0; k < 9; ++k)
        {
            NormalisableRange<float> range = k == 0 ? NormalisableRange<float> (-60.0f, 6.0f, 0.1f, 2.5f)
                                           : k == 1 ? NormalisableRange<float> (-1.0f, 1.0f, 0.01f)
                                                    : NormalisableRange<float> (0.0f, 1.0f, 0.001f);
            auto attrs = AudioParameterFloatAttributes();
            if (k == 0) attrs = attrs.withLabel ("dB");
            group->addChild (std::make_unique<AudioParameterFloat> (ParameterID { paramId (i, kSuffix[k]), 1 },
                                                                    name + " " + kCaption[k], range, defaults[k], attrs));
        }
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
        for (int k = 0; k < 9; ++k)
            instPtrs[i].p[k] = apvts.getRawParameterValue (paramId (i, kSuffix[k]));
    reverbSize = apvts.getRawParameterValue ("reverb_size");
    reverbMix = apvts.getRawParameterValue ("reverb_mix");
    master = apvts.getRawParameterValue ("master");

    exportPool = std::make_unique<ThreadPool> (1);
    genSettings.seed = (uint32_t) (Time::currentTimeMillis() % 100000);
    generate();
}

BardbarianProcessor::~BardbarianProcessor()
{
    cancelExport.store (true);
    exportPool.reset();   // waits for a running export to stop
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
    blockEvents.reserve (4096);
    lastHostPpq = -1.0;
    hostWasPlaying = false;
}

std::array<bard::InstrumentParams, bard::NumInstruments> BardbarianProcessor::currentInstrumentParams() const
{
    std::array<bard::InstrumentParams, bard::NumInstruments> a {};
    for (int i = 0; i < bard::NumInstruments; ++i)
    {
        auto& p = a[(size_t) i];
        float* f[9] = { &p.levelDb, &p.pan, &p.brightness, &p.attack, &p.release, &p.ensemble, &p.drive, &p.vibrato, &p.tone };
        for (int k = 0; k < 9; ++k) *f[k] = instPtrs[i].p[k]->load();
    }
    return a;
}

bard::GlobalParams BardbarianProcessor::currentGlobalParams() const
{
    return { reverbSize->load(), reverbMix->load(), master->load() };
}

void BardbarianProcessor::pullParameters()
{
    const auto a = currentInstrumentParams();
    for (int i = 0; i < bard::NumInstruments; ++i) engine.setInstrumentParams (i, a[(size_t) i]);
    engine.setGlobalParams (currentGlobalParams());
}

// ---------------------------------------------------------------------------
// Composer
// ---------------------------------------------------------------------------
bard::GenSettings BardbarianProcessor::getGenSettings() const { return genSettings; }

void BardbarianProcessor::generate()
{
    publish (bard::compose (genSettings));
}

void BardbarianProcessor::generateWithNewSeed()
{
    genSettings.seed = (uint32_t) Random::getSystemRandom().nextInt (999999) + 1;
    generate();
}

bard::GenResult BardbarianProcessor::getCurrent() const
{
    const ScopedLock sl (currentLock);
    return current;
}

String BardbarianProcessor::getSummary() const
{
    const ScopedLock sl (currentLock);
    return String (current.summary);
}

String BardbarianProcessor::suggestedName() const
{
    const ScopedLock sl (currentLock);
    return String (bard::suggestedFileName (genSettings, current));
}

void BardbarianProcessor::publish (const bard::GenResult& r)
{
    auto seq = std::make_shared<PlaySequence>();
    seq->events = r.score.flatten();
    seq->loopSeconds = r.score.lengthSeconds();
    seq->loopQuarters = r.score.lengthQuarters();
    for (const auto& t : r.score.tempos)
        seq->tempo.push_back ({ r.score.tickToSeconds (t.tick), (double) t.tick / bard::kPPQ, t.bpm });

    {
        const ScopedLock sl (currentLock);
        current = r;
    }
    {
        const SpinLock::ScopedLockType sl (seqLock);
        if (published) graveyard.push_back (published);
        published = seq;
        newSequence.store (true);
    }
    // free sequences the audio thread no longer holds
    {
        const SpinLock::ScopedLockType sl (seqLock);
        graveyard.erase (std::remove_if (graveyard.begin(), graveyard.end(),
                                         [] (const std::shared_ptr<const PlaySequence>& p) { return p.use_count() == 1; }),
                         graveyard.end());
    }
    sendChangeMessage();
}

// ---------------------------------------------------------------------------
// Playback
// ---------------------------------------------------------------------------
void BardbarianProcessor::startPreview()
{
    stopRequested.store (false);
    startRequested.store (true);
}

void BardbarianProcessor::stopPreview()
{
    startRequested.store (false);
    stopRequested.store (true);
}

void BardbarianProcessor::emitWindow (const PlaySequence& seq, double from, double to, bool byQuarters, int n, double unitsPerSample)
{
    const double len = byQuarters ? seq.loopQuarters : seq.loopSeconds;
    if (len <= 0.0 || seq.events.empty()) return;
    auto key = [byQuarters] (const bard::TimedEvent& e) { return byQuarters ? e.quarters : e.seconds; };
    auto emitRange = [&] (double a, double b, double offsetUnits) {
        auto it = std::lower_bound (seq.events.begin(), seq.events.end(), a,
                                    [&] (const bard::TimedEvent& e, double v) { return key (e) < v; });
        for (; it != seq.events.end() && key (*it) < b; ++it)
        {
            const int off = (int) std::floor ((key (*it) - a + offsetUnits) / unitsPerSample);
            blockEvents.push_back ({ jlimit (0, n - 1, off), it->status, it->data1, it->data2 });
        }
    };
    emitRange (from, std::min (to, len), 0.0);
    double done = len - from;
    double rest = to - len;
    while (rest > 0.0)   // wrap (more than once only for absurdly short loops)
    {
        emitRange (0.0, std::min (rest, len), done);
        done += len;
        rest -= len;
    }
}

void BardbarianProcessor::collectSequenceEvents (int n)
{
    auto allOff = [this] {
        for (uint8_t ch = 0; ch < bard::NumInstruments; ++ch)
            blockEvents.push_back ({ 0, (uint8_t) (0xB0 | ch), 123, 0 });
    };

    if (newSequence.load())
    {
        const SpinLock::ScopedTryLockType sl (seqLock);
        if (sl.isLocked())
        {
            active = published;
            newSequence.store (false);
            if (previewing.load() || followingHost.load()) allOff();
            previewPos = 0.0;
            lastHostPpq = -1.0;
        }
    }
    if (stopRequested.exchange (false))
    {
        if (previewing.load()) allOff();
        previewing.store (false);
    }
    if (startRequested.exchange (false))
    {
        if (previewing.load()) allOff();
        previewPos = 0.0;
        previewing.store (true);
    }
    if (! active) { playheadQuarters.store (-1.0); return; }
    const PlaySequence& seq = *active;

    // ---- follow the host transport ----
    bool hostPlaying = false;
    double ppq = 0.0, bpm = 120.0;
    if (syncToHost.load())
        if (auto* ph = getPlayHead())
            if (auto pos = ph->getPosition())
            {
                hostPlaying = pos->getIsPlaying();
                if (auto p = pos->getPpqPosition()) ppq = *p; else hostPlaying = false;
                if (auto b = pos->getBpm()) bpm = *b;
            }

    if (hostPlaying && seq.loopQuarters > 0.0)
    {
        const double qPerSample = bpm / 60.0 / sr;
        double from = std::fmod (ppq, seq.loopQuarters);
        if (from < 0) from += seq.loopQuarters;
        if (! hostWasPlaying || lastHostPpq < 0.0 || std::abs (ppq - lastHostPpq) > 0.05)
        {
            allOff();   // started or jumped: begin cleanly
        }
        if (previewing.load()) { previewing.store (false); }
        emitWindow (seq, from, from + n * qPerSample, true, n, qPerSample);
        lastHostPpq = ppq + n * qPerSample;
        hostWasPlaying = true;
        followingHost.store (true);
        playheadQuarters.store (from);
        // seconds at this quarter (score tempo map) for the display
        double secs = 0.0;
        for (size_t i = 0; i < seq.tempo.size(); ++i)
        {
            const double qEnd = i + 1 < seq.tempo.size() ? seq.tempo[i + 1].quarters : 1e18;
            if (from < qEnd) { secs = seq.tempo[i].seconds + (from - seq.tempo[i].quarters) * 60.0 / seq.tempo[i].bpm; break; }
        }
        playheadSeconds.store (secs);
        return;
    }
    if (hostWasPlaying)
    {
        allOff();
        hostWasPlaying = false;
        lastHostPpq = -1.0;
        followingHost.store (false);
    }

    // ---- internal preview ----
    if (previewing.load() && seq.loopSeconds > 0.0)
    {
        const double secPerSample = 1.0 / sr;
        emitWindow (seq, previewPos, previewPos + n * secPerSample, false, n, secPerSample);
        previewPos = std::fmod (previewPos + n * secPerSample, seq.loopSeconds);
        playheadSeconds.store (previewPos);
        playheadQuarters.store (seq.secondsToQuarters (previewPos));
    }
    else
        playheadQuarters.store (-1.0);
}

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
        blockEvents.push_back ({ jlimit (0, n - 1, meta.samplePosition), d[0],
                                 m.getRawDataSize() > 1 ? d[1] : (uint8_t) 0,
                                 m.getRawDataSize() > 2 ? d[2] : (uint8_t) 0 });
    }
    // input routing applies to incoming MIDI only; the generated loop always plays multitimbrally
    const int routing = inputRouting.load();
    if (routing >= 0)
        for (auto& e : blockEvents) e.status = (uint8_t) ((e.status & 0xF0) | (routing & 0x0F));
    collectSequenceEvents (n);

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
        engine.process (L, R, n, blockEvents.data(), (int) blockEvents.size());
    for (int c = 2; c < buffer.getNumChannels(); ++c) buffer.clear (c, 0, n);
}

// ---------------------------------------------------------------------------
// Export
// ---------------------------------------------------------------------------
File BardbarianProcessor::writeTempMidi (int trackIndex)
{
    const auto r = getCurrent();
    String name = suggestedName();
    if (trackIndex >= 0 && trackIndex < (int) r.score.tracks.size())
        name << "_" << bard::instrumentId (r.score.tracks[(size_t) trackIndex].instrument);
    auto dir = File::getSpecialLocation (File::tempDirectory).getChildFile ("Bardbarian");
    dir.createDirectory();
    auto f = dir.getChildFile (name + ".mid");
    String err;
    return exportMidi (f, trackIndex, err) ? f : File();
}

bool BardbarianProcessor::exportMidi (const File& f, int trackIndex, String& error)
{
    const auto r = getCurrent();
    if (r.score.empty()) { error = "Nothing generated yet"; return false; }
    const auto bytes = r.score.toMidiFile (trackIndex);
    f.deleteFile();
    if (! f.replaceWithData (bytes.data(), bytes.size())) { error = "Cannot write " + f.getFullPathName(); return false; }
    return true;
}

void BardbarianProcessor::startAudioExport (const File& f, bool mp3, std::function<void (bool, String)> done)
{
    if (exporting.exchange (true)) { if (done) done (false, "An export is already running"); return; }
    cancelExport.store (false);
    exportProgress.store (0.0f);
    const auto r = getCurrent();
    const auto inst = currentInstrumentParams();
    const auto glob = currentGlobalParams();

    exportPool->addJob ([this, r, inst, glob, f, mp3, done] {
        bard::RenderOptions o;
        o.sampleRate = 48000.0;
        o.loopReady = true;
        o.progress = [this] (double p) { exportProgress.store ((float) p * 0.9f); return ! cancelExport.load(); };
        bard::StereoBuffer audio;
        bool ok = bard::renderScore (r.score, inst, glob, o, audio);
        String msg;
        if (ok)
        {
            std::vector<uint8_t> bytes;
            std::string err;
            if (mp3) ok = bard::encodeMp3 (audio, 320, bytes, err);
            else bytes = bard::encodeWav (audio, 24);
            if (! ok) msg = err;
            else
            {
                f.deleteFile();
                ok = f.replaceWithData (bytes.data(), bytes.size());
                msg = ok ? "Saved " + f.getFileName() : "Cannot write " + f.getFullPathName();
            }
        }
        else msg = cancelExport.load() ? "Export cancelled" : "Render failed";
        exportProgress.store (1.0f);
        exporting.store (false);
        MessageManager::callAsync ([done, ok, msg] { if (done) done (ok, msg); });
    });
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
        const float v[9] = { ip.levelDb, ip.pan, ip.brightness, ip.attack, ip.release, ip.ensemble, ip.drive, ip.vibrato, ip.tone };
        for (int k = 0; k < 9; ++k) set (paramId (i, kSuffix[k]), v[k]);
    }
    set ("reverb_size", p.global.reverbSize);
    set ("reverb_mix", p.global.reverbMix);
    set ("master", p.global.masterDb);
}

void BardbarianProcessor::getStateInformation (MemoryBlock& destData)
{
    auto state = apvts.copyState();
    const auto& g = genSettings;
    state.setProperty ("program", currentProgram, nullptr);
    state.setProperty ("gen_style", g.style, nullptr);
    state.setProperty ("gen_key", g.key, nullptr);
    state.setProperty ("gen_mode", g.mode, nullptr);
    state.setProperty ("gen_tempo", g.tempo, nullptr);
    state.setProperty ("gen_length", g.lengthSeconds, nullptr);
    state.setProperty ("gen_seed", (int64) g.seed, nullptr);
    state.setProperty ("gen_intensity", g.intensity, nullptr);
    state.setProperty ("gen_choir", g.choir, nullptr);
    state.setProperty ("gen_perc", g.percussion, nullptr);
    state.setProperty ("gen_accel", g.accelerando, nullptr);
    state.setProperty ("sync_host", syncToHost.load(), nullptr);
    state.setProperty ("input_routing", inputRouting.load(), nullptr);
    if (auto xml = state.createXml()) copyXmlToBinary (*xml, destData);
}

void BardbarianProcessor::setStateInformation (const void* data, int sizeInBytes)
{
    if (auto xml = getXmlFromBinary (data, sizeInBytes))
        if (xml->hasTagName (apvts.state.getType()))
        {
            auto tree = ValueTree::fromXml (*xml);
            currentProgram = tree.getProperty ("program", 0);
            bard::GenSettings g;
            g.style = tree.getProperty ("gen_style", g.style);
            g.key = tree.getProperty ("gen_key", g.key);
            g.mode = tree.getProperty ("gen_mode", g.mode);
            g.tempo = tree.getProperty ("gen_tempo", g.tempo);
            g.lengthSeconds = tree.getProperty ("gen_length", g.lengthSeconds);
            g.seed = (uint32_t) (int64) tree.getProperty ("gen_seed", (int64) genSettings.seed);
            g.intensity = (float) (double) tree.getProperty ("gen_intensity", (double) g.intensity);
            g.choir = tree.getProperty ("gen_choir", g.choir);
            g.percussion = tree.getProperty ("gen_perc", g.percussion);
            g.accelerando = tree.getProperty ("gen_accel", g.accelerando);
            syncToHost.store ((bool) tree.getProperty ("sync_host", true));
            inputRouting.store ((int) tree.getProperty ("input_routing", -1));
            apvts.replaceState (tree);
            genSettings = g;
            generate();   // same settings + seed = the same loop
        }
}

AudioProcessorEditor* BardbarianProcessor::createEditor() { return new BardbarianEditor (*this); }

AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new BardbarianProcessor(); }
