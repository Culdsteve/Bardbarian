#include "PluginProcessor.h"
#include "PluginEditor.h"
#include "Engine/NameGenerator.h"
#include "Engine/ExtraModes.h"
#include "Engine/HostedPresets.h"

using namespace arp;

namespace
{
template <typename Owner>
void addDescParams (juce::AudioProcessorValueTreeState::ParameterLayout& layout, const std::vector<ParamDesc<Owner>>& descs)
{
    for (auto& d : descs)
    {
        if (d.choices.size() > 0)
            layout.add (std::make_unique<juce::AudioParameterChoice> (juce::ParameterID { d.id, 1 }, d.name, d.choices, (int) d.defV));
        else if (d.isBool)
            layout.add (std::make_unique<juce::AudioParameterBool> (juce::ParameterID { d.id, 1 }, d.name, d.defV > 0.5f));
        else
        {
            juce::NormalisableRange<float> r (d.minV, d.maxV);
            if (d.id.contains ("Voices") || d.id.contains ("Semi")) r.interval = 1.0f;
            if (d.centre > 0) r.setSkewForCentre (d.centre);
            auto suffix = d.suffix;
            layout.add (std::make_unique<juce::AudioParameterFloat> (juce::ParameterID { d.id, 1 }, d.name, r, d.defV,
                juce::AudioParameterFloatAttributes().withStringFromValueFunction ([suffix] (float v, int)
                {
                    return (std::abs (v) >= 100.0f ? juce::String ((int) std::round (v)) : juce::String (v, 2)) + suffix;
                })));
        }
    }
}

template <typename Owner>
void bindRaw (juce::AudioProcessorValueTreeState& apvts, const std::vector<ParamDesc<Owner>>& descs,
              std::vector<std::pair<std::atomic<float>*, float Owner::*>>& out)
{
    for (auto& d : descs)
        out.emplace_back (apvts.getRawParameterValue (d.id), d.member);
}

void setParamValue (juce::AudioProcessorValueTreeState& apvts, const juce::String& id, float v)
{
    if (auto* p = apvts.getParameter (id))
        p->setValueNotifyingHost (p->convertTo0to1 (v));
}
} // namespace

juce::AudioProcessorValueTreeState::ParameterLayout BardbarianProcessor::createLayout()
{
    juce::AudioProcessorValueTreeState::ParameterLayout layout;
    auto pct = juce::AudioParameterFloatAttributes().withStringFromValueFunction ([] (float v, int) { return juce::String ((int) std::round (v * 100.0f)) + "%"; });
    layout.add (std::make_unique<juce::AudioParameterFloat> (juce::ParameterID { IDs::density, 1 }, "Density", juce::NormalisableRange<float> (0.0f, 1.0f), 0.6f, pct));
    layout.add (std::make_unique<juce::AudioParameterFloat> (juce::ParameterID { IDs::range, 1 }, "Range", juce::NormalisableRange<float> (0.0f, 1.0f), 0.4f,
        juce::AudioParameterFloatAttributes().withStringFromValueFunction ([] (float v, int) { return juce::String (arp::Generator::rangeOctaves (v)) + " oct"; })));
    {
        juce::NormalisableRange<float> r (0.25f, 4.0f);
        r.setSkewForCentre (1.0f);
        layout.add (std::make_unique<juce::AudioParameterFloat> (juce::ParameterID { IDs::speed, 1 }, "Speed", r, 1.0f,
            juce::AudioParameterFloatAttributes().withStringFromValueFunction ([] (float v, int) { return juce::String (v, 2) + "x"; })));
    }
    layout.add (std::make_unique<juce::AudioParameterInt> (juce::ParameterID { IDs::length, 1 }, "Length (bars)", 1, 16, 4,
        juce::AudioParameterIntAttributes().withStringFromValueFunction ([] (int v, int) { return juce::String (v) + (v == 1 ? " bar" : " bars"); })));
    layout.add (std::make_unique<juce::AudioParameterBool> (juce::ParameterID { IDs::sound, 1 }, "Sound", true));
    layout.add (std::make_unique<juce::AudioParameterBool> (juce::ParameterID { IDs::fx, 1 }, "FX", true));
    layout.add (std::make_unique<juce::AudioParameterBool> (juce::ParameterID { IDs::loop, 1 }, "Loop", true));
    layout.add (std::make_unique<juce::AudioParameterBool> (juce::ParameterID { IDs::chord, 1 }, "Play Arp As Chord", false));
    juce::StringArray chordNames;
    for (auto& c : Theory::chordTypes()) chordNames.add (c.name);
    layout.add (std::make_unique<juce::AudioParameterChoice> (juce::ParameterID { IDs::chordType, 1 }, "Chord Type", chordNames, 1));
    layout.add (std::make_unique<juce::AudioParameterBool> (juce::ParameterID { IDs::hostSync, 1 }, "Follow Host", true));
    layout.add (std::make_unique<juce::AudioParameterChoice> (juce::ParameterID { IDs::strumType, 1 }, "Strum Type", ArpPlayer::strumTypeNames(), 0));
    {
        juce::NormalisableRange<float> r (0.0f, 2000.0f);
        r.setSkewForCentre (150.0f);
        layout.add (std::make_unique<juce::AudioParameterFloat> (juce::ParameterID { IDs::strum, 1 }, "Strum", r, 40.0f,
            juce::AudioParameterFloatAttributes().withStringFromValueFunction ([] (float v, int)
            {
                return v >= 1000.0f ? juce::String (v / 1000.0f, 2) + " s" : juce::String ((int) std::round (v)) + " ms";
            })));
    }
    layout.add (std::make_unique<juce::AudioParameterFloat> (juce::ParameterID { IDs::strumVary, 1 }, "Strum Vary", juce::NormalisableRange<float> (0.0f, 1.0f), 0.15f, pct));
    layout.add (std::make_unique<juce::AudioParameterInt> (juce::ParameterID { IDs::octave, 1 }, "Octave", -3, 3, 0,
        juce::AudioParameterIntAttributes().withStringFromValueFunction ([] (int v, int) { return (v > 0 ? "+" : "") + juce::String (v) + " oct"; })));
    layout.add (std::make_unique<juce::AudioParameterBool> (juce::ParameterID { IDs::restart, 1 }, "Restart On Release", true));

    // rests, loop end
    layout.add (std::make_unique<juce::AudioParameterFloat> (juce::ParameterID { IDs::rest, 1 }, "Rest", juce::NormalisableRange<float> (0.0f, 1.0f), 0.0f, pct));
    layout.add (std::make_unique<juce::AudioParameterFloat> (juce::ParameterID { IDs::loopEnd, 1 }, "Loop End", juce::NormalisableRange<float> (0.0f, 1.0f, 0.0625f), 0.25f,
        juce::AudioParameterFloatAttributes().withStringFromValueFunction ([] (float v, int)
        {
            const int sixteenths = (int) std::round (v * 16.0f);
            if (sixteenths == 0) return juce::String ("Off");
            if (sixteenths == 16) return juce::String ("1 bar");
            int num = sixteenths, den = 16;
            while (num % 2 == 0 && den > 1) { num /= 2; den /= 2; }
            return juce::String (num) + "/" + juce::String (den) + " bar";
        })));
    addDescParams (layout, SynthParams::descriptors());
    addDescParams (layout, FxParams::descriptors());
    return layout;
}

namespace
{
const juce::StringArray& regenIds()   { static const juce::StringArray a { IDs::density, IDs::range, IDs::length, IDs::rest, IDs::loopEnd }; return a; }

const SynthPreset* findFactoryPreset (const juce::String& name)
{
    for (auto& p : SynthPresets::factory())
        if (p.name == name) return &p;
    return nullptr;
}
} // namespace

BardbarianProcessor::BardbarianProcessor()
    : AudioProcessor (BusesProperties().withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "PARAMS", createLayout())
{
    bindRaw (apvts, SynthParams::descriptors(), synthRaw);
    bindRaw (apvts, FxParams::descriptors(), fxRaw);
    for (auto& id : regenIds()) apvts.addParameterListener (id, this);

    formatManager.addDefaultFormats();
    if (auto xml = juce::XmlDocument::parse (knownPluginsFile()))
        knownPlugins.recreateFromXml (*xml);

    rng.setSeedRandomly();
    T.seed = rng.nextInt64() & 0x7fffffff;
    // first impression: the Forge March (12/8 + 10/8, G minor, a horn call)
    Generator::applySaga (T.clip, 0);
    const auto& sd = Generator::sagaDefaults (0);
    T.genMode = sd.mode;
    T.genStyle = sd.style;
    currentPresetName = sd.preset;
    if (auto* p = findFactoryPreset (currentPresetName)) applySynthPreset (*p);
    applyMixerPreset (Mixer::defaultPreset());
    regenPending.store (false);
    generateNew (false);
    startTimerHz (30);
}

BardbarianProcessor::~BardbarianProcessor()
{
    stopTimer();
    for (auto& id : regenIds()) apvts.removeParameterListener (id, this);
    const juce::ScopedLock sl (T.hostedLock);
    T.hosted.reset();
}

bool BardbarianProcessor::isBusesLayoutSupported (const BusesLayout& l) const
{
    return l.getMainOutputChannelSet() == juce::AudioChannelSet::stereo();
}

void BardbarianProcessor::prepareToPlay (double sr, int block)
{
    fxChain.prepare (sr, block);
    previewCollector.reset (sr);
    previewMidi.ensureSize (1024);
    inMidi.ensureSize (8192);
    outMidi.ensureSize (16384);
    keyboardState.reset();
    auto& h = T;
    h.synth.prepare (sr, block);
    h.drums.prepare (sr, block);
    h.player.prepare (sr);
    chainPlayer.prepare (sr);
    h.midi.ensureSize (16384);
    h.hostedMidi.ensureSize (16384);
    h.mixBuffer.setSize (2, block);
    const juce::ScopedLock sl (h.hostedLock);
    if (h.hosted != nullptr)
    {
        h.hosted->setRateAndBufferSizeDetails (sr, block);
        h.hosted->prepareToPlay (sr, block);
        h.hostBuffer.setSize (juce::jmax (2, h.hosted->getTotalNumInputChannels(), h.hosted->getTotalNumOutputChannels()), block);
    }
}

void BardbarianProcessor::releaseResources()
{
    const juce::ScopedLock sl (T.hostedLock);
    if (T.hosted != nullptr) T.hosted->releaseResources();
}

SynthParams BardbarianProcessor::synthParamsSnapshot() const
{
    SynthParams p;
    for (auto& r : synthRaw) p.*(r.second) = r.first->load();
    return p;
}

FxParams BardbarianProcessor::fxParamsSnapshot() const
{
    FxParams p;
    for (auto& r : fxRaw) p.*(r.second) = r.first->load();
    return p;
}

void BardbarianProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midi)
{
    juce::ScopedNoDenormals noDenormals;
    const int n = buffer.getNumSamples();
    buffer.clear();

    const bool chainOn = chainPlaying.load();
    auto clipPtr = (chainOn ? chainPlayer : T.player).getClip();
    double bpm = clipPtr ? clipPtr->bpm : 90.0;
    bool transport = playing.load();
    const bool follow = apvts.getRawParameterValue (IDs::hostSync)->load() > 0.5f;
    if (follow && wrapperType != juce::AudioProcessor::wrapperType_Standalone)
        if (auto* ph = getPlayHead())
            if (auto pos = ph->getPosition())
            {
                if (auto b = pos->getBpm()) bpm = *b;
                if (pos->getIsPlaying() && ! chainOn) transport = true;
            }

    keyboardState.processNextMidiBuffer (midi, 0, n, true);
    inMidi.clear();
    inMidi.addEvents (midi, 0, n, 0);
    midi.clear();

    const bool doPanic = panicRequested.exchange (false);
    if (doPanic)
    {
        keyboardState.allNotesOff (0);
        fxChain.reset();
    }

    // piano-roll key previews go straight to the instrument, never through the arp
    previewMidi.clear();
    previewCollector.removeNextBlockOfMessages (previewMidi, n);

    const bool rec = recording.load();
    const bool sound = apvts.getRawParameterValue (IDs::sound)->load() > 0.5f;

    auto& h = T;
    h.midi.clear();
    if (chainOn)
    {
        // pattern chain: plays once (or loops with LOOP) on the same instrument; live keys still sound
        if (h.wasChain == false) { h.player.allNotesOff (h.midi, 0); h.wasChain = true; }
        h.midi.addEvents (inMidi, 0, n, 0);
        auto st = playerSettings (true);
        chainPlayer.process (h.midi, n, bpm, st);
        if (chainPlayer.consumeSinglePassFinished()) chainPlaying.store (false);
    }
    else
    {
        if (h.wasChain) { chainPlayer.allNotesOff (h.midi, 0); h.wasChain = false; }
        h.midi.addEvents (inMidi, 0, n, 0);
        auto st = playerSettings (transport);
        st.recording = rec;
        h.player.process (h.midi, n, bpm, st);
    }
    if (doPanic)
    {
        h.player.allNotesOff (h.midi, 0);
        chainPlayer.allNotesOff (h.midi, 0);
        h.synth.allNotesOff (0, false);
        h.drums.allNotesOff();
    }
    if (! previewMidi.isEmpty()) h.midi.addEvents (previewMidi, 0, n, 0);

    if (h.mixBuffer.getNumSamples() < n) h.mixBuffer.setSize (2, n, false, false, true);
    for (int c = 0; c < 2; ++c) h.mixBuffer.clear (c, 0, n);

    bool usedHosted = false;
    {
        const juce::ScopedTryLock tl (h.hostedLock);
        if (tl.isLocked() && h.hosted != nullptr)
        {
            usedHosted = true;
            h.hostedMidi.clear();
            if (sound)
                for (const auto meta : h.midi)   // the drum track (channel 10) stays on the built-in drums
                {
                    const auto m = meta.getMessage();
                    if (! (m.getChannel() == DrumKit::channel && m.isNoteOnOrOff())) h.hostedMidi.addEvent (m, meta.samplePosition);
                }
            const int ch = juce::jmax (2, h.hostBuffer.getNumChannels());
            if (h.hostBuffer.getNumSamples() < n || h.hostBuffer.getNumChannels() < ch)
                h.hostBuffer.setSize (ch, n, false, false, true);
            juce::AudioBuffer<float> view (h.hostBuffer.getArrayOfWritePointers(), h.hostBuffer.getNumChannels(), n);
            view.clear();
            h.hosted->processBlock (view, h.hostedMidi);
            for (int c = 0; c < 2; ++c)
                h.mixBuffer.copyFrom (c, 0, view, juce::jmin (c, view.getNumChannels() - 1), 0, n);
        }
    }
    if (! usedHosted)
    {
        h.synth.setParams (synthParamsSnapshot());
        h.synth.renderNextBlock (h.mixBuffer, h.midi, 0, n);
    }
    h.drums.render (h.mixBuffer, h.midi, 0, n);   // always the built-in percussion, also with a hosted VST3
    if (sound)
        for (int c = 0; c < 2; ++c) buffer.addFrom (c, 0, h.mixBuffer, c, 0, n);

    // MIDI out on channel 1
    for (const auto meta : h.midi) midi.addEvent (meta.getMessage(), meta.samplePosition);

    if (! chainOn && h.player.consumeSinglePassFinished())
        playing.store (false);

    fxChain.process (buffer, fxParamsSnapshot(), bpm, apvts.getRawParameterValue (IDs::fx)->load() > 0.5f);
    outLevel.store (juce::jmax (outLevel.load() * 0.9f, buffer.getMagnitude (0, n)));
}

ArpPlayer::Settings BardbarianProcessor::playerSettings (bool transport) const
{
    auto get = [this] (const juce::String& id) { return apvts.getRawParameterValue (id)->load(); };
    ArpPlayer::Settings st;
    st.transportPlaying = transport;
    st.loop = get (IDs::loop) > 0.5f;
    st.speed = get (IDs::speed);
    st.restartOnRelease = get (IDs::restart) > 0.5f;
    st.strumType = (int) get (IDs::strumType);
    st.strumMs = get (IDs::strum);
    st.strumVary = get (IDs::strumVary);
    st.chordMode = get (IDs::chord) > 0.5f;
    st.chordType = (int) get (IDs::chordType);
    st.octave = (int) std::round (get (IDs::octave));
    return st;
}

void BardbarianProcessor::previewNote (int pitch, bool on)
{
    if (pitch < 0 || pitch > 127) return;
    auto m = on ? juce::MidiMessage::noteOn (1, pitch, 0.8f) : juce::MidiMessage::noteOff (1, pitch);
    m.setTimeStamp (juce::Time::getMillisecondCounterHiRes() * 0.001);
    previewCollector.addMessageToQueue (m);
}

// ============================================================================ clip & history
void BardbarianProcessor::pushClipToAudio()
{
    auto& h = T;
    auto sp = std::make_shared<const Clip> (h.clip);
    h.retired.push_back (h.player.getClip());
    if (h.retired.size() > 32) h.retired.erase (h.retired.begin());
    h.player.setClip (sp);
    sendChangeMessage();
}

void BardbarianProcessor::replaceCurrent (Clip c)
{
    auto& h = T;
    h.clip = std::move (c);
    if (h.historyIndex >= 0 && h.historyIndex < (int) h.history.size()) h.history[(size_t) h.historyIndex] = h.clip;
    else { h.history = { h.clip }; h.historyIndex = 0; }
    pushClipToAudio();
}

void BardbarianProcessor::commitClip (Clip c, bool pushUndo)
{
    auto& h = T;
    c.clampToLength();
    h.clip = std::move (c);
    if (selectedBar >= h.clip.numBars()) selectedBar = -1;   // the selected bar no longer exists
    if (pushUndo)
    {
        if (h.historyIndex >= 0 && h.historyIndex < (int) h.history.size() && h.history[(size_t) h.historyIndex].sameContent (h.clip)
            && h.history[(size_t) h.historyIndex].lengthBeats == h.clip.lengthBeats)
        {
            h.history[(size_t) h.historyIndex] = h.clip; // only selection changed
        }
        else
        {
            h.history.resize ((size_t) (h.historyIndex + 1));
            h.history.push_back (h.clip);
            if (h.history.size() > 200) h.history.erase (h.history.begin());
            h.historyIndex = (int) h.history.size() - 1;
        }
    }
    pushClipToAudio();
}

void BardbarianProcessor::updateClipNoUndo (Clip c)
{
    T.clip = std::move (c);
    pushClipToAudio();
}

void BardbarianProcessor::beginEditGesture()
{
    auto& h = T;
    if (h.historyIndex >= 0 && h.historyIndex < (int) h.history.size())
        h.history[(size_t) h.historyIndex] = h.clip;
}

void BardbarianProcessor::undo()
{
    if (! canUndo()) return;
    T.clip = T.history[(size_t) --T.historyIndex];
    T.section = T.clip.section;
    pushClipToAudio();
}

void BardbarianProcessor::redo()
{
    if (! canRedo()) return;
    T.clip = T.history[(size_t) ++T.historyIndex];
    T.section = T.clip.section;
    pushClipToAudio();
}

// ============================================================================ generator
GenParams BardbarianProcessor::genParams() const
{
    auto get = [this] (const juce::String& id) { return apvts.getRawParameterValue (id)->load(); };
    GenParams g;
    g.mode = T.genMode;
    g.style = T.genStyle;
    g.section = T.section;
    g.density = get (IDs::density);
    g.range = get (IDs::range);
    g.lengthBars = (int) get (IDs::length);
    g.seed = T.seed;
    return g;
}

Clip BardbarianProcessor::postProcess (Clip c, juce::int64 seed, int noteLen) const
{
    Generator::applyRests (c, apvts.getRawParameterValue (IDs::rest)->load(), seed);
    // the Ending section finishes on a held final chord: no loop-end gap there
    if (c.section != Generator::SectionEnding)
        Generator::applyLoopEnd (c, apvts.getRawParameterValue (IDs::loopEnd)->load() * c.beatsPerBar());
    Transforms::setNoteLength (c, noteLen < 0 ? noteLength : noteLen, false);
    refreshBass (c);
    refreshDrums (c, seed);
    if (noteLen >= 0 && bassOn)
    {
        Clip b = c; b.notes = c.bass; b.bass.clear();
        Transforms::setNoteLength (b, noteLen, false);
        c.bass = b.notes;
    }
    return c;
}

void BardbarianProcessor::refreshBass (Clip& c) const
{
    c.bass.clear();
    if (! bassOn) return;
    Clip b = c;
    b.notes = Generator::makeBass (c);
    b.bass.clear();
    Transforms::setNoteLength (b, noteLength, false);   // the note-length setting covers the bass too
    c.bass = b.notes;
}

void BardbarianProcessor::refreshDrums (Clip& c, juce::int64 seed) const
{
    c.drums.clear();
    if (drumsOn) c.drums = Generator::makeDrums (c, seed >= 0 ? seed : T.seed);
}

void BardbarianProcessor::setDrumsOn (bool on)
{
    drumsOn = on;
    Clip c = T.clip;
    refreshDrums (c);
    commitClip (c);
}

void BardbarianProcessor::setBassOn (bool on)
{
    bassOn = on;
    Clip c = T.clip;
    refreshBass (c);
    commitClip (c);
}

void BardbarianProcessor::setNoteLength (int index)
{
    noteLength = juce::jlimit (0, Transforms::noteLengthNames().size() - 1, index);
    if (noteLength == 0) { sendChangeMessage(); return; }   // Free: leave the current notes alone
    const int len = noteLength;
    applyTransform ([len] (Clip& c) { Transforms::setNoteLength (c, len, true); });
}

Clip BardbarianProcessor::confine (Clip c) const
{
    return selectedBar >= 0 ? Transforms::mergeBar (T.clip, c, selectedBar) : c;
}

void BardbarianProcessor::setSelectedBar (int bar)
{
    selectedBar = bar >= 0 && bar < T.clip.numBars() ? bar : -1;
    sendChangeMessage();
}

void BardbarianProcessor::applyTransform (const std::function<void (Clip&)>& fn)
{
    Clip c = T.clip;
    Transforms::applyInBar (c, selectedBar, fn);
    commitClip (c);
}

void BardbarianProcessor::generateNew (bool newSeed)
{
    if (newSeed) T.seed = rng.nextInt64() & 0x7fffffff;
    commitClip (confine (postProcess (Generator::generate (T.clip, genParams()), T.seed)), true);
}

void BardbarianProcessor::applyMoodContext (Clip& c, int mood, juce::Random& r) const
{
    const auto m = ExtraModes::moodContext (mood, r);
    if (! isLocked ("scale"))       c.scaleIndex = m.scaleIndex;
    if (! isLocked ("bpm"))         c.bpm = m.bpm;
    if (! isLocked ("progression") && m.progression.isNotEmpty())
        c.progression = Generator::sectionProgression (Theory::parseProgression (m.progression), c.section);
}

void BardbarianProcessor::pickMood (int mood)
{
    T.genMode = GenMode::Theme;
    T.genStyle = juce::jlimit (0, (int) ExtraModes::moods().size() - 1, mood);
    Clip ctx = T.clip;
    applyMoodContext (ctx, T.genStyle, rng);
    T.seed = rng.nextInt64() & 0x7fffffff;
    commitClip (confine (postProcess (Generator::generate (ctx, genParams()), T.seed)), true);
}

void BardbarianProcessor::regenerateFromKnobs()
{
    // Same seed => density/range/length/rest changes reshape the current idea instead of replacing it.
    auto c = postProcess (Generator::generate (T.clip, genParams()), T.seed);
    c.name = T.clip.name;
    commitClip (confine (c), true);
}

void BardbarianProcessor::setSection (int section, bool regenerate)
{
    T.section = juce::jlimit (0, Generator::sectionNames().size() - 1, section);
    regenPending.store (false);
    if (regenerate) regenerateFromKnobs();
    else sendChangeMessage();
}

std::vector<int> BardbarianProcessor::makeInversions()
{
    Clip c = T.clip;
    auto inv = Transforms::inversions (c, rng, selectedBar);
    bool any = false;
    for (auto k : inv) any |= k >= 0;
    if (! any) return {};
    refreshBass (c);
    refreshDrums (c);
    commitClip (confine (c));
    return inv;
}

void BardbarianProcessor::makeVariation()
{
    auto c = Generator::variation (T.clip, rng);
    refreshBass (c);
    refreshDrums (c);
    commitClip (confine (c));
}

void BardbarianProcessor::diceContext (Clip& c, juce::Random& r) const
{
    // the dice stay inside the saga's world: its metre and tempo (varied), modal minor keys
    if (! isLocked ("saga")) c.saga = r.nextInt (Generator::sagaNames().size());
    const auto& d = Generator::sagaDefaults (c.saga);
    if (! isLocked ("key"))    c.key = r.nextFloat() < 0.4f ? d.key : r.nextInt (12);
    if (! isLocked ("scale"))
    {
        static const int modal[] = { 1, 1, 2, 3, 7 };   // natural minor (twice), Dorian, Phrygian, harmonic minor
        c.scaleIndex = r.nextFloat() < 0.5f ? d.scaleIndex : modal[r.nextInt (5)];
    }
    if (! isLocked ("sig"))    c.sig = d.sig;
    if (! isLocked ("bpm"))    c.bpm = std::round (d.bpm * (0.9 + r.nextFloat() * 0.2));
    if (! isLocked ("progression"))
    {
        auto presets = Theory::progressionPresets();
        const auto base = Theory::parseProgression (r.nextFloat() < 0.5f ? juce::String (d.progression) : presets[r.nextInt (juce::jmin (12, presets.size()))]);
        c.progression = Generator::sectionProgression (base, c.section);
    }
}

void BardbarianProcessor::setSaga (int saga, bool regenerate)
{
    Clip c = T.clip;
    Generator::applySaga (c, saga, [this] (const juce::String& k) { return isLocked (k); });
    const auto& d = Generator::sagaDefaults (saga);
    if (! isLocked ("mode"))  T.genMode = d.mode;
    if (! isLocked ("style")) T.genStyle = T.genMode == d.mode ? d.style : 0;
    if (! isLocked ("density")) setParamValue (apvts, IDs::density, d.density);
    if (! isLocked ("instrument") && T.hosted == nullptr)
        if (auto* p = findFactoryPreset (d.preset)) applySynthPreset (*p);
    regenPending.store (false);
    T.clip = c;
    if (regenerate) generateNew (true);
    else commitClip (c, true);
}

void BardbarianProcessor::rollDice()
{
    auto r = [this] (float lo, float hi) { return lo + rng.nextFloat() * (hi - lo); };
    Clip c = T.clip;
    const bool inBar = selectedBar >= 0;   // a selected bar: only its notes change, the clip's context stays
    if (! inBar) diceContext (c, rng);
    const auto& sd = Generator::sagaDefaults (c.saga);
    if (! isLocked ("section")) T.section = rng.nextInt (Generator::sectionNames().size());
    if (! isLocked ("mode"))   T.genMode = Generator::randomMode (rng);
    if (! isLocked ("style"))  T.genStyle = rng.nextInt (Generator::stylesFor (T.genMode).size());
    else                       T.genStyle = juce::jlimit (0, Generator::stylesFor (T.genMode).size() - 1, T.genStyle);
    if (! isLocked ("mode") && ! isLocked ("style") && rng.nextFloat() < 0.3f) { T.genMode = sd.mode; T.genStyle = sd.style; }
    if (! inBar && T.genMode == GenMode::Theme) applyMoodContext (c, T.genStyle, rng);
    if (! isLocked ("density")) setParamValue (apvts, IDs::density, r (0.25f, 0.9f));
    if (! isLocked ("range"))   setParamValue (apvts, IDs::range, r (0.1f, 0.8f));
    if (! isLocked ("rest"))    setParamValue (apvts, IDs::rest, rng.nextFloat() < 0.5f ? 0.0f : r (0.05f, 0.4f));
    if (! isLocked ("speed") && ! inBar)
    {
        static const float speeds[] = { 1.0f, 1.0f, 1.0f, 1.0f, 0.5f, 2.0f };
        setParamValue (apvts, IDs::speed, speeds[rng.nextInt (6)]);
    }
    if (! isLocked ("length") && ! inBar)
    {
        static const int bars[] = { 2, 4, 4, 4, 8 };
        setParamValue (apvts, IDs::length, (float) bars[rng.nextInt (5)]);
    }
    if (! isLocked ("noteLength")) noteLength = rng.nextFloat() < 0.5f ? 0 : 1 + rng.nextInt (Transforms::noteLengthNames().size() - 1);
    if (! isLocked ("chordType") && ! inBar) setParamValue (apvts, IDs::chordType, (float) rng.nextInt ((int) Theory::chordTypes().size()));
    if (! isLocked ("instrument") && T.hosted == nullptr && ! inBar)
    {
        if (rng.nextFloat() < 0.5f) { if (auto* p = findFactoryPreset (sd.preset)) applySynthPreset (*p); }
        else randomSynthPreset();
    }
    diceHostedPreset = {};
    if (! isLocked ("vstPreset") && T.hosted != nullptr && ! inBar) diceHostedPreset = randomHostedPreset();

    regenPending.store (false); // we regenerate right now
    if (inBar)
    {
        T.seed = rng.nextInt64() & 0x7fffffff;
        Clip full = postProcess (Generator::generate (T.clip, genParams()), T.seed);
        Transforms::selectAll (full, false);
        if (! isLocked ("vel"))  Transforms::randomizeVelocities (full, rng);
        if (! isLocked ("gate")) Transforms::randomizeGates (full, rng);
        commitClip (confine (full), true);
        return;
    }
    T.clip = c;
    generateNew (true);

    // velocity / gate lanes are re-rolled too, unless locked
    Clip x = T.clip;
    Transforms::selectAll (x, false);
    if (! isLocked ("vel"))  Transforms::randomizeVelocities (x, rng);
    if (! isLocked ("gate")) Transforms::randomizeGates (x, rng);
    replaceCurrent (x);
}

void BardbarianProcessor::randomizeVelocities()
{
    applyTransform ([this] (Clip& c) { Transforms::randomizeVelocities (c, rng); });
}

void BardbarianProcessor::randomizeGates()
{
    applyTransform ([this] (Clip& c) { Transforms::randomizeGates (c, rng); });
}

void BardbarianProcessor::parameterChanged (const juce::String& id, float)
{
    juce::ignoreUnused (id);
    regenPending.store (true);
    lastKnobChange.store (juce::Time::getMillisecondCounter());
}

void BardbarianProcessor::timerCallback()
{
    if (regenPending.load() && juce::Time::getMillisecondCounter() - lastKnobChange.load() > 120)
    {
        regenPending.store (false);
        regenerateFromKnobs();
    }

    if (recording.load())
    {
        bool any = false;
        T.player.recordFifo.drain ([this, &any] (const RecEvent& e) { T.recEvents.push_back (e); any = true; });
        if (any || ! T.recPreview.empty())
        {
            T.recPreview.clear();
            for (auto& t : takeNotes (T.player.getRecordBeat()))
            {
                auto nn = t.note;
                nn.start += t.strum;
                T.recPreview.push_back (nn);
            }
        }
        if (any) ++recPreviewVersion;
    }

    if (wasRecordingUi && ! recording.load()) finishRecording();
    wasRecordingUi = recording.load();
}

// ============================================================================ transport / recording
void BardbarianProcessor::setPlaying (bool p)
{
    if (p) chainPlaying.store (false);
    playing.store (p);
    if (! p && recording.load()) setRecording (false);
}

void BardbarianProcessor::stopPressed()
{
    if (playing.load() || recording.load()) setPlaying (false);   // first press: pause where we are
    else seek (0.0);                                              // second press: back to the start
}

void BardbarianProcessor::seek (double beat)
{
    const double b = juce::jlimit (0.0, juce::jmax (0.0, T.clip.lengthBeats), beat);
    T.player.seek (b);
}

void BardbarianProcessor::setRecording (bool r)
{
    if (r)
    {
        chainPlaying.store (false);
        T.recEvents.clear();
        T.recPreview.clear();
        T.player.recordFifo.drain ([] (const RecEvent&) {});
        T.recStartPos = T.player.getPlayheadBeat();
        if (T.recStartPos >= T.clip.lengthBeats - 1.0e-6) T.recStartPos = 0;
        ++recPreviewVersion;
        if (recLoop) setParamValue (apvts, IDs::loop, 1.0f);   // loop recording needs a looping clip
        recording.store (true);
        wasRecordingUi = true;
        if (! playing.load()) setPlaying (true);   // chord mode records its chords from the transport too
    }
    else
    {
        recording.store (false);
    }
    sendChangeMessage();
}

std::vector<BardbarianProcessor::TakeNote> BardbarianProcessor::takeNotes (double nowBeat) const
{
    const auto& h = T;
    const double speed = juce::jmax (0.0625, (double) apvts.getRawParameterValue (IDs::speed)->load());
    const double len = juce::jmax (0.25, h.clip.lengthBeats);
    // Where a note lands in the clip timeline, and how real beats map onto clip beats.
    // Positions are the *unstrummed* chord start; the strum offset is carried separately so
    // quantizing snaps the chord, not each strummed note.
    const bool clipTime = recLoop || recOverdub;
    const double factor = clipTime ? speed : 1.0;
    auto place = [&] (const RecEvent& e)
    {
        const double b = e.beat - e.strum;
        if (recLoop)
        {
            if (e.clipPos >= 0) return e.clipPos;
            return std::fmod (h.recStartPos + b * speed, len);
        }
        return recOverdub ? h.recStartPos + b * speed : b;
    };

    std::vector<TakeNote> out;
    std::array<int, 128> open; open.fill (-1);
    for (auto& e : h.recEvents)
    {
        if (e.pitch < 0 || e.pitch > 127) continue;
        auto& o = open[(size_t) e.pitch];
        if (o >= 0)
        {
            auto& t = out[(size_t) o];
            t.note.length = juce::jmax (1.0 / 32.0, (e.beat - t.onBeat) * factor);
            o = -1;
        }
        if (e.velocity > 0)
        {
            Note n;
            n.pitch = e.pitch;
            n.start = place (e);
            n.velocity = e.velocity;
            n.length = 1.0 / 32.0;
            o = (int) out.size();
            out.push_back ({ n, e.beat, e.strum * factor });
        }
    }
    for (int p = 0; p < 128; ++p)
        if (open[(size_t) p] >= 0)
        {
            auto& t = out[(size_t) open[(size_t) p]];
            t.note.length = juce::jmax (1.0 / 32.0, (nowBeat - t.onBeat) * factor);
        }
    return out;
}

void BardbarianProcessor::finishRecording()
{
    wasRecordingUi = false;
    double last = 0;
    T.player.recordFifo.drain ([this] (const RecEvent& e) { T.recEvents.push_back (e); });
    for (auto& e : T.recEvents) last = juce::jmax (last, e.beat);
    auto take = takeNotes (last);
    T.recEvents.clear();
    T.recPreview.clear();
    ++recPreviewVersion;
    if (take.empty()) { sendChangeMessage(); return; }

    const double speed = juce::jmax (0.0625, (double) apvts.getRawParameterValue (IDs::speed)->load());
    const Clip& R = T.clip;
    const double bpb = R.beatsPerBar();
    const double grid = R.grid;
    const bool linear = ! recLoop && ! recOverdub;

    // Snap the chord start (not the strummed note) to the grid, then put the strum back.
    auto toNotes = [&] (const std::vector<TakeNote>& take, double shift, double len, bool wrap)
    {
        std::vector<Note> out;
        for (auto& t : take)
        {
            Note n = t.note;
            n.start -= shift;
            if (snapRecording)
            {
                n.start = std::round (n.start / grid) * grid;
                n.length = juce::jmax (grid, std::round (n.length / grid) * grid);
            }
            n.start += t.strum;
            if (wrap && len > 0) { n.start = std::fmod (n.start, len); if (n.start < 0) n.start += len; }
            n.selected = false;
            out.push_back (n);
        }
        return out;
    };

    if (linear)
    {
        // A linear take becomes a new clip, trimmed to the bar so it starts musically.
        double first = 1e9;
        for (auto& t : take) first = juce::jmin (first, t.note.start);
        const double shift = std::floor (first / bpb) * bpb;
        double maxEnd = 0;
        for (auto& t : take) maxEnd = juce::jmax (maxEnd, t.note.start - shift + t.strum + t.note.length);
        const double len = juce::jmax (bpb, std::ceil (maxEnd / bpb - 0.02) * bpb);
        Clip rc = R;
        rc.lengthBeats = len;
        rc.notes = toNotes (take, shift, len, false);
        rc.name = NameGenerator::generate (rc, rng) + " (Take)";
        commitClip (rc, true);
        library.push_back (T.clip);
        sendChangeMessage();
        return;
    }

    double newLen = R.lengthBeats;
    if (! recLoop)
    {
        // Linear overdub: the clip grows if the take runs past its end.
        double maxEnd = 0;
        for (auto& t : take) maxEnd = juce::jmax (maxEnd, t.note.start + t.strum + t.note.length);
        newLen = juce::jmax (newLen, std::ceil (maxEnd / bpb - 0.02) * bpb);
    }

    if (recLoop && ! recOverdub)
    {
        // Replace: keep the most recent loop's worth of notes.
        const double window = newLen / speed;
        take.erase (std::remove_if (take.begin(), take.end(), [&] (const TakeNote& t) { return t.onBeat < last - window - 1.0e-6; }), take.end());
    }
    Clip c = T.clip;
    c.lengthBeats = newLen;
    if (! recOverdub) c.notes.clear();
    for (auto& n : c.notes) n.selected = false;
    for (auto n : toNotes (take, 0.0, newLen, recLoop))
    {
        bool dup = false;
        for (auto& e : c.notes)
            if (e.pitch == n.pitch && std::abs (e.start - n.start) < 0.05) { dup = true; break; }
        if (! dup) c.notes.push_back (n);
    }
    commitClip (c, true);
    sendChangeMessage();
}

// ============================================================================ synth presets / templates
void BardbarianProcessor::applySynthPreset (const SynthPreset& p)
{
    for (auto& kv : p.values) setParamValue (apvts, kv.first, kv.second);
    currentPresetName = p.name;
    currentPresetCategory = p.category;
    applyEqPreset (FxChain::eqPresetForCategory (p.category));
    sendChangeMessage();
}

SynthPreset BardbarianProcessor::currentSynthAsPreset (const juce::String& name) const
{
    SynthPreset p;
    p.name = name;
    p.category = currentPresetCategory;
    p.values = collectValues (synthParamsSnapshot(), SynthParams::descriptors());
    p.factory = false;
    return p;
}

void BardbarianProcessor::applyEqPreset (int index)
{
    const auto& e = FxChain::eqPresets();
    const auto& q = e[(size_t) juce::jlimit (0, (int) e.size() - 1, index)];
    setParamValue (apvts, "fx_eqLowCut", q.lowCut);
    setParamValue (apvts, "fx_eqLowGain", q.lowGain);
    setParamValue (apvts, "fx_eqMidFreq", q.midFreq);
    setParamValue (apvts, "fx_eqMidGain", q.midGain);
    setParamValue (apvts, "fx_eqMidQ", q.midQ);
    setParamValue (apvts, "fx_eqHighGain", q.highGain);
    setParamValue (apvts, "fx_eqHighCut", q.highCut);
}

void BardbarianProcessor::randomSynthPreset (const juce::String& category)
{
    applySynthPreset (SynthPresets::randomIntelligent (rng, category));
}

static juce::ValueTree paramsSubset (const juce::AudioProcessorValueTreeState& apvts, const juce::String& prefix, const juce::String& type)
{
    juce::ValueTree v (type);
    for (auto* p : apvts.processor.getParameters())
        if (auto* rp = dynamic_cast<juce::RangedAudioParameter*> (p))
            if (rp->getParameterID().startsWith (prefix))
                v.setProperty (rp->getParameterID(), rp->convertFrom0to1 (rp->getValue()), nullptr);
    return v;
}

static void applySubset (juce::AudioProcessorValueTreeState& apvts, const juce::ValueTree& v)
{
    for (int i = 0; i < v.getNumProperties(); ++i)
    {
        auto id = v.getPropertyName (i).toString();
        if (apvts.getParameter (id) != nullptr) setParamValue (apvts, id, (float) (double) v.getProperty (id));
    }
}

juce::ValueTree BardbarianProcessor::hostedState() const
{
    const auto& h = T;
    if (h.hosted == nullptr) return {};
    juce::ValueTree v ("HOSTED");
    if (auto xml = h.hosted->getPluginDescription().createXml())
        v.setProperty ("desc", xml->toString(), nullptr);
    juce::MemoryBlock mb;
    h.hosted->getStateInformation (mb);
    v.setProperty ("state", mb.toBase64Encoding(), nullptr);
    return v;
}

void BardbarianProcessor::restoreHosted (const juce::ValueTree& v)
{
    auto xml = juce::XmlDocument::parse (v.getProperty ("desc").toString());
    if (xml == nullptr) return;
    juce::PluginDescription d;
    if (! d.loadFromXml (*xml)) return;
    juce::String err;
    if (! loadHostedPlugin (d, err)) return;
    juce::MemoryBlock mb;
    mb.fromBase64Encoding (v.getProperty ("state").toString());
    auto& h = T;
    const juce::ScopedLock sl (h.hostedLock);
    if (h.hosted != nullptr && mb.getSize() > 0) h.hosted->setStateInformation (mb.getData(), (int) mb.getSize());
}

bool BardbarianProcessor::saveInstrumentTemplate (const juce::String& name)
{
    auto v = paramsSubset (apvts, "s_", "INSTRUMENT_TEMPLATE");
    v.setProperty ("version", 3, nullptr);
    v.setProperty ("templateName", name, nullptr);
    v.setProperty ("presetName", currentPresetName, nullptr);
    v.setProperty ("category", currentPresetCategory, nullptr);
    auto hs = hostedState();
    if (hs.isValid()) v.appendChild (hs, nullptr);
    if (auto xml = v.createXml())
        return xml->writeTo (instrumentTemplateDir().getChildFile (ClipIO::safeFileName (name) + ".bbinst"));
    return false;
}

bool BardbarianProcessor::loadInstrumentTemplate (const juce::File& f)
{
    auto xml = juce::XmlDocument::parse (f);
    if (xml == nullptr) return false;
    auto v = juce::ValueTree::fromXml (*xml);
    applySubset (apvts, v);
    const auto tname = v.getProperty ("templateName", f.getFileNameWithoutExtension()).toString();
    currentPresetName = v.getProperty ("presetName", tname).toString();
    currentPresetCategory = v.getProperty ("category", "User").toString();
    if ((int) v.getProperty ("version", 1) >= 2)
    {
        // templates carry the VST3 instrument (and its patch); older ones may hold a second slot, ignored
        juce::ValueTree hv;
        for (auto c : v)
            if (c.hasType ("HOSTED") && (int) c.getProperty ("hand", 0) == 0) { hv = c; break; }
        if (hv.isValid()) restoreHosted (hv);
        else unloadHostedPlugin();
    }
    sendChangeMessage();
    return true;
}

bool BardbarianProcessor::saveFxTemplate (const juce::String& name)
{
    auto v = paramsSubset (apvts, "fx_", "FX_TEMPLATE");
    v.setProperty ("templateName", name, nullptr);
    if (auto xml = v.createXml())
        return xml->writeTo (fxTemplateDir().getChildFile (ClipIO::safeFileName (name) + ".bbfx"));
    return false;
}

bool BardbarianProcessor::loadFxTemplate (const juce::File& f)
{
    auto xml = juce::XmlDocument::parse (f);
    if (xml == nullptr) return false;
    applySubset (apvts, juce::ValueTree::fromXml (*xml));
    return true;
}

// ============================================================================ generator templates
bool BardbarianProcessor::saveGeneratorTemplate (const juce::File& f)
{
    juce::ValueTree v ("GEN_TEMPLATE");
    v.setProperty ("version", 1, nullptr);
    v.setProperty ("templateName", f.getFileNameWithoutExtension(), nullptr);
    v.appendChild (apvts.copyState(), nullptr);   // every parameter: generator, performance, synth, FX, mixer

    juce::ValueTree x ("SETTINGS");
    x.setProperty ("genMode", (int) T.genMode, nullptr);
    x.setProperty ("genStyle", T.genStyle, nullptr);
    x.setProperty ("section", T.section, nullptr);
    x.setProperty ("bassOn", bassOn, nullptr);
    x.setProperty ("drumsOn", drumsOn, nullptr);
    x.setProperty ("noteLength", noteLength, nullptr);
    x.setProperty ("exportKey", exportKey, nullptr);
    x.setProperty ("exportOctave", exportOctave, nullptr);
    x.setProperty ("mixerPreset", currentMixerPreset, nullptr);
    x.setProperty ("presetName", currentPresetName, nullptr);
    x.setProperty ("presetCategory", currentPresetCategory, nullptr);
    x.setProperty ("snapRec", snapRecording, nullptr);
    juce::StringArray lk;
    for (auto& kv : locks) if (kv.second) lk.add (kv.first);
    x.setProperty ("locks", lk.joinIntoString (","), nullptr);
    v.appendChild (x, nullptr);

    auto ctx = T.clip.toValueTree();   // saga, key, scale, time signature, BPM, progression, grid... but no notes
    for (int i = ctx.getNumChildren(); --i >= 0;) ctx.removeChild (i, nullptr);
    v.appendChild (ctx, nullptr);

    if (auto xml = v.createXml()) return xml->writeTo (f);
    return false;
}

bool BardbarianProcessor::loadGeneratorTemplate (const juce::File& f)
{
    auto xml = juce::XmlDocument::parse (f);
    if (xml == nullptr) return false;
    auto v = juce::ValueTree::fromXml (*xml);
    if (! v.hasType ("GEN_TEMPLATE")) return false;

    auto params = v.getChildWithName (apvts.state.getType());
    if (params.isValid())
        for (auto p : params)
            if (p.hasProperty ("id") && apvts.getParameter (p.getProperty ("id").toString()) != nullptr)
                setParamValue (apvts, p.getProperty ("id").toString(), (float) (double) p.getProperty ("value"));

    auto x = v.getChildWithName ("SETTINGS");
    T.genMode = genModeFromInt ((int) x.getProperty ("genMode", (int) T.genMode));
    T.genStyle = juce::jlimit (0, Generator::stylesFor (T.genMode).size() - 1, (int) x.getProperty ("genStyle", T.genStyle));
    T.section = juce::jlimit (0, Generator::sectionNames().size() - 1, (int) x.getProperty ("section", T.section));
    bassOn = x.getProperty ("bassOn", bassOn);
    drumsOn = x.getProperty ("drumsOn", drumsOn);
    noteLength = juce::jlimit (0, Transforms::noteLengthNames().size() - 1, (int) x.getProperty ("noteLength", noteLength));
    exportKey = juce::jlimit (-1, 11, (int) x.getProperty ("exportKey", exportKey));
    exportOctave = juce::jlimit (-2, 2, (int) x.getProperty ("exportOctave", exportOctave));
    currentMixerPreset = x.getProperty ("mixerPreset", currentMixerPreset);
    currentPresetName = x.getProperty ("presetName", currentPresetName).toString();
    currentPresetCategory = x.getProperty ("presetCategory", currentPresetCategory).toString();
    snapRecording = x.getProperty ("snapRec", snapRecording);
    locks.clear();
    for (auto& k : juce::StringArray::fromTokens (x.getProperty ("locks", "").toString(), ",", ""))
        if (k.isNotEmpty()) locks[k] = true;

    auto ctxTree = v.getChildWithName ("CLIP");
    if (ctxTree.isValid())
    {
        auto ctx = Clip::fromValueTree (ctxTree);
        Clip c = T.clip;
        c.saga = ctx.saga; c.key = ctx.key; c.scaleIndex = ctx.scaleIndex; c.sig = ctx.sig; c.bpm = ctx.bpm;
        c.progression = ctx.progression; c.grid = ctx.grid; c.rootOctave = ctx.rootOctave;
        c.section = ctx.section;
        replaceCurrent (c);
    }
    regenPending.store (false);
    generateNew (false);   // same seed, the template's settings (undoable)
    regenPending.store (false);
    sendChangeMessage();
    return true;
}

// ============================================================================ state
juce::ValueTree BardbarianProcessor::extraState() const
{
    juce::ValueTree v ("EXTRA");
    v.setProperty ("genMode", (int) T.genMode, nullptr);
    v.setProperty ("format", 4, nullptr);
    v.setProperty ("genStyle", T.genStyle, nullptr);
    v.setProperty ("section", T.section, nullptr);
    v.setProperty ("seed", (juce::int64) T.seed, nullptr);
    v.setProperty ("theme", themeName, nullptr);
    v.setProperty ("uiScale", uiScale, nullptr);
    v.setProperty ("presetName", currentPresetName, nullptr);
    v.setProperty ("presetCategory", currentPresetCategory, nullptr);
    v.setProperty ("snapRec", snapRecording, nullptr);
    v.setProperty ("recLoop", recLoop, nullptr);
    v.setProperty ("recOverdub", recOverdub, nullptr);
    v.setProperty ("mixerPreset", currentMixerPreset, nullptr);
    v.setProperty ("exportKey", exportKey, nullptr);
    v.setProperty ("exportOctave", exportOctave, nullptr);
    v.setProperty ("bassOn", bassOn, nullptr);
    v.setProperty ("drumsOn", drumsOn, nullptr);
    v.setProperty ("noteLength", noteLength, nullptr);
    juce::StringArray lk;
    for (auto& kv : locks) if (kv.second) lk.add (kv.first);
    v.setProperty ("locks", lk.joinIntoString (","), nullptr);

    auto cur = T.clip.toValueTree();
    cur.setProperty ("role", "current", nullptr);
    v.appendChild (cur, nullptr);

    juce::ValueTree lib ("LIBRARY");
    for (auto& c : library) lib.appendChild (c.toValueTree(), nullptr);
    v.appendChild (lib, nullptr);

    juce::ValueTree ch ("CHAIN");
    for (auto& e : chain)
    {
        juce::ValueTree ce ("E");
        ce.setProperty ("i", e.clipIndex, nullptr);
        ce.setProperty ("r", e.repeats, nullptr);
        ch.appendChild (ce, nullptr);
    }
    v.appendChild (ch, nullptr);

    auto hs = hostedState();
    if (hs.isValid()) v.appendChild (hs, nullptr);
    return v;
}

void BardbarianProcessor::restoreExtraState (const juce::ValueTree& v)
{
    T.genMode = genModeFromInt ((int) v.getProperty ("genMode", 0));
    T.genStyle = v.getProperty ("genStyle", 0);
    T.section = juce::jlimit (0, Generator::sectionNames().size() - 1, (int) v.getProperty ("section", (int) Generator::SectionVerse));
    T.seed = (juce::int64) v.getProperty ("seed", 1);
    themeName = v.getProperty ("theme", themeName).toString();
    uiScale = (float) (double) v.getProperty ("uiScale", 1.0);
    currentPresetName = v.getProperty ("presetName", currentPresetName).toString();
    currentPresetCategory = v.getProperty ("presetCategory", currentPresetCategory).toString();
    snapRecording = v.getProperty ("snapRec", true);
    recLoop = v.getProperty ("recLoop", false);
    recOverdub = v.getProperty ("recOverdub", false);
    currentMixerPreset = v.getProperty ("mixerPreset", Mixer::defaultPreset());
    exportKey = juce::jlimit (-1, 11, (int) v.getProperty ("exportKey", -1));
    exportOctave = juce::jlimit (-2, 2, (int) v.getProperty ("exportOctave", 0));
    bassOn = v.getProperty ("bassOn", false);
    drumsOn = v.getProperty ("drumsOn", false);
    noteLength = juce::jlimit (0, Transforms::noteLengthNames().size() - 1, (int) v.getProperty ("noteLength", 0));
    locks.clear();
    for (auto& k : juce::StringArray::fromTokens (v.getProperty ("locks", "").toString(), ",", ""))
        if (k.isNotEmpty()) locks[k] = true;

    for (auto c : v)
        if (c.hasType ("CLIP") && c.getProperty ("role").toString() != "left")   // 3.0 sessions also stored a left hand: ignored
            commitClip (Clip::fromValueTree (c), true);

    library.clear();
    for (auto c : v.getChildWithName ("LIBRARY")) library.push_back (Clip::fromValueTree (c));
    chain.clear();
    for (auto e : v.getChildWithName ("CHAIN"))
        chain.push_back ({ (int) e.getProperty ("i", 0), (int) e.getProperty ("r", 1) });

    for (auto c : v)
        if (c.hasType ("HOSTED") && (int) c.getProperty ("hand", 0) == 0) { restoreHosted (c); break; }
    sendChangeMessage();
}

void BardbarianProcessor::getStateInformation (juce::MemoryBlock& dest)
{
    juce::ValueTree root ("BARDBARIAN3");
    root.setProperty ("version", 2, nullptr);
    root.appendChild (apvts.copyState(), nullptr);
    root.appendChild (extraState(), nullptr);
    if (auto xml = root.createXml()) copyXmlToBinary (*xml, dest);
}

void BardbarianProcessor::setStateInformation (const void* data, int size)
{
    auto xml = getXmlFromBinary (data, size);
    if (xml == nullptr) return;
    auto root = juce::ValueTree::fromXml (*xml);
    if (! root.hasType ("BARDBARIAN3")) return;
    auto params = root.getChildWithName (apvts.state.getType());
    if (params.isValid()) apvts.replaceState (params);
    regenPending.store (false);
    restoreExtraState (root.getChildWithName ("EXTRA"));
    regenPending.store (false);
}

bool BardbarianProcessor::savePreset (const juce::File& f)
{
    juce::MemoryBlock mb;
    getStateInformation (mb);
    auto xml = getXmlFromBinary (mb.getData(), (int) mb.getSize());
    return xml != nullptr && xml->writeTo (f);
}

bool BardbarianProcessor::loadPreset (const juce::File& f)
{
    auto xml = juce::XmlDocument::parse (f);
    if (xml == nullptr) return false;
    juce::MemoryBlock mb;
    copyXmlToBinary (*xml, mb);
    setStateInformation (mb.getData(), (int) mb.getSize());
    return true;
}

// ============================================================================ export
Clip BardbarianProcessor::bakeForExport (const Clip& c, int passes) const
{
    auto baked = OfflineRenderer::bake (c, playerSettings (true), passes);
    Transforms::transposeForExport (baked, exportKey, exportOctave);
    return baked;
}

juce::String BardbarianProcessor::exportBaseName (const Clip& src) const
{
    Clip c = src;
    c.notes.clear();
    Transforms::transposeForExport (c, exportKey, 0);
    return ClipIO::exportBaseName (c);
}

juce::String BardbarianProcessor::exportBaseName() const { return exportBaseName (T.clip); }

bool BardbarianProcessor::exportClipMidi (const Clip& c, const juce::File& f) const
{
    // melody file + "<name> Bass.mid" when the clip has a bass, "<name> Drums.mid" when it has drums
    return ! ClipIO::writeMidiWithBass (bakeForExport (c, 1), f).isEmpty();
}

bool BardbarianProcessor::exportMidi (const juce::File& f) { return exportClipMidi (T.clip, f); }

juce::StringArray BardbarianProcessor::writeTempMidiForDrag (const Clip& c) const
{
    auto dir = juce::File::getSpecialLocation (juce::File::tempDirectory).getChildFile ("BardbarianDrag");
    dir.createDirectory();
    auto f = dir.getChildFile (ClipIO::safeFileName (exportBaseName (c)) + ".mid");
    ClipIO::bassFileFor (f).deleteFile();
    ClipIO::drumsFileFor (f).deleteFile();
    juce::StringArray paths;
    for (auto& w : ClipIO::writeMidiWithBass (bakeForExport (c, 1), f)) paths.add (w.getFullPathName());
    return paths;
}

juce::StringArray BardbarianProcessor::writeTempMidiForDrag() { return writeTempMidiForDrag (T.clip); }

juce::AudioBuffer<float> BardbarianProcessor::renderHostedPart (const Clip& baked, double sr, double tail)
{
    auto& h = T;
    const juce::ScopedLock sl (h.hostedLock); // the audio thread outputs silence meanwhile
    if (h.hosted == nullptr) return {};
    const int block = getBlockSize() > 0 ? getBlockSize() : 512;
    double lastBeat = baked.lengthBeats;
    for (auto& n : baked.notes) lastBeat = juce::jmax (lastBeat, n.start + n.playedLength());
    const int total = (int) ((lastBeat * 60.0 / juce::jmax (1.0, baked.bpm) + tail) * sr);

    ArpPlayer p;   // plays the baked notes as they are: no chord, strum or octave processing
    p.prepare (sr);
    auto c = baked;
    c.lengthBeats = lastBeat + 1.0;
    p.setClip (std::make_shared<Clip> (c));
    ArpPlayer::Settings st;
    st.transportPlaying = true;
    st.loop = false;

    h.hosted->reset();
    juce::AudioBuffer<float> out (2, juce::jmax (1, total));
    out.clear();
    juce::AudioBuffer<float> tmp (juce::jmax (2, h.hosted->getTotalNumInputChannels(), h.hosted->getTotalNumOutputChannels()), block);
    juce::MidiBuffer midi;
    for (int pos = 0; pos < total; pos += block)
    {
        const int n = juce::jmin (block, total - pos);
        midi.clear();
        p.process (midi, n, baked.bpm, st);
        juce::AudioBuffer<float> view (tmp.getArrayOfWritePointers(), tmp.getNumChannels(), n);
        view.clear();
        h.hosted->processBlock (view, midi);
        for (int ch = 0; ch < 2; ++ch) out.copyFrom (ch, pos, view, juce::jmin (ch, view.getNumChannels() - 1), 0, n);
    }
    h.hosted->reset();
    return out;
}

juce::AudioBuffer<float> BardbarianProcessor::renderAudio (const Clip& baked, double tail)
{
    const double sr = getSampleRate() > 0 ? getSampleRate() : 44100.0;
    std::vector<juce::AudioBuffer<float>> parts;
    if (T.hosted != nullptr)
    {
        Clip melodic = baked;
        melodic.drums.clear();
        parts.push_back (renderHostedPart (melodic, sr, tail));
        if (! baked.drums.empty())   // the drums always play on the built-in percussion
        {
            Clip d = baked;
            d.notes.clear();
            d.bass.clear();
            parts.push_back (OfflineRenderer::renderDry (d, synthParamsSnapshot(), sr, tail));
        }
    }
    else parts.push_back (OfflineRenderer::renderDry (baked, synthParamsSnapshot(), sr, tail));
    auto mix = OfflineRenderer::mixAndMaster (parts, { 0.0f, 0.0f }, fxParamsSnapshot(), baked.bpm, sr,
                                              apvts.getRawParameterValue (IDs::fx)->load() > 0.5f);
    // With the mixer on, its limiter already sets the final level; otherwise normalise.
    if (apvts.getRawParameterValue ("fx_mxOn")->load() < 0.5f) OfflineRenderer::normalise (mix, -1.0f);
    return mix;
}

bool BardbarianProcessor::exportClipAudio (const Clip& c, const juce::File& f, int passes, double tail)
{
    const double sr = getSampleRate() > 0 ? getSampleRate() : 44100.0;
    auto audio = renderAudio (bakeForExport (c, passes), tail);
    return OfflineRenderer::writeAudioFile (audio, sr, f);
}

bool BardbarianProcessor::exportAudio (const juce::File& f, int passes, double tail) { return exportClipAudio (T.clip, f, passes, tail); }

// ============================================================================ batch
Clip BardbarianProcessor::makeRandomClip (const Clip& context, juce::Random& r, bool dice) const
{
    auto rr = [&r] (float lo, float hi) { return lo + r.nextFloat() * (hi - lo); };
    Clip ctx = context;
    ctx.notes.clear();
    auto g = genParams();
    g.seed = r.nextInt64() & 0x7fffffff;
    if (dice)
    {
        diceContext (ctx, r);
        if (! isLocked ("section")) g.section = r.nextInt (Generator::sectionNames().size());
        if (! isLocked ("mode"))    g.mode = Generator::randomMode (r);
        if (! isLocked ("style"))   g.style = r.nextInt (Generator::stylesFor (g.mode).size());
        g.style = juce::jlimit (0, Generator::stylesFor (g.mode).size() - 1, g.style);
        if (g.mode == GenMode::Theme) applyMoodContext (ctx, g.style, r);
        if (! isLocked ("density")) g.density = rr (0.25f, 0.9f);
        if (! isLocked ("range"))   g.range = rr (0.1f, 0.8f);
        if (! isLocked ("length"))  { static const int bars[] = { 2, 4, 4, 4, 8 }; g.lengthBars = bars[r.nextInt (5)]; }
    }
    int noteLen = noteLength;
    if (dice && ! isLocked ("noteLength")) noteLen = r.nextFloat() < 0.5f ? 0 : 1 + r.nextInt (Transforms::noteLengthNames().size() - 1);
    auto c = postProcess (Generator::generate (ctx, g), g.seed, noteLen);
    if (dice)
    {
        if (! isLocked ("vel"))  Transforms::randomizeVelocities (c, r);
        if (! isLocked ("gate")) Transforms::randomizeGates (c, r);
    }
    return c;
}

juce::String BardbarianProcessor::exportItem (const Clip& item, const juce::File& folder, bool midi, bool mp3, bool wav)
{
    auto baked = bakeForExport (item, 1);
    const auto base = ClipIO::safeFileName (ClipIO::exportBaseName (baked));
    // one unique stem for every file type of this item
    juce::String stem = base;
    for (int i = 2; folder.getChildFile (stem + ".mid").exists() || folder.getChildFile (stem + ".mp3").exists()
                    || folder.getChildFile (stem + ".wav").exists() || folder.getChildFile (stem + " Bass.mid").exists()
                    || folder.getChildFile (stem + " Drums.mid").exists(); ++i)
        stem = base + " (" + juce::String (i) + ")";
    bool ok = true;
    if (midi) ok = ! ClipIO::writeMidiWithBass (baked, folder.getChildFile (stem + ".mid")).isEmpty() && ok;
    if (mp3 || wav)
    {
        const double sr = getSampleRate() > 0 ? getSampleRate() : 44100.0;
        auto audio = renderAudio (baked, 5.0);
        if (mp3) ok = OfflineRenderer::writeAudioFile (audio, sr, folder.getChildFile (stem + ".mp3")) && ok;
        if (wav) ok = OfflineRenderer::writeAudioFile (audio, sr, folder.getChildFile (stem + ".wav")) && ok;
    }
    return ok ? stem : juce::String();
}

// ============================================================================ editing / import / mixer
void BardbarianProcessor::clearAll()
{
    applyTransform ([] (Clip& c) { c.notes.clear(); c.bass.clear(); c.drums.clear(); });
}

bool BardbarianProcessor::importMidi (const juce::File& f, juce::String& error)
{
    juce::FileInputStream in (f);
    juce::MidiFile mf;
    if (! in.openedOk() || ! mf.readFrom (in, true)) { error = "Could not read " + f.getFileName(); return false; }
    auto imported = Clip::fromMidiFile (mf, f.getFileNameWithoutExtension());
    if (imported.notes.empty()) { error = f.getFileName() + " has no notes"; return false; }

    Clip c = T.clip;   // keep key, scale, progression, grid
    c.name = imported.name;
    c.notes = imported.notes;
    c.sig = imported.sig;
    c.bpm = juce::jlimit (30.0, 240.0, imported.bpm);
    c.lengthBeats = juce::jlimit (c.beatsPerBar(), c.beatsPerBar() * 64.0, imported.lengthBeats);
    c.clampToLength();
    refreshBass (c);
    refreshDrums (c);
    commitClip (c);
    return true;
}

void BardbarianProcessor::applyMixerPreset (int index)
{
    const auto& ps = Mixer::presets();
    if (index < 0 || index >= (int) ps.size()) return;
    for (auto& kv : FxChain::mixerPresetValues (ps[(size_t) index])) setParamValue (apvts, kv.first, kv.second);
    currentMixerPreset = index;
    sendChangeMessage();
}

// ============================================================================ pattern section
void BardbarianProcessor::saveClipToLibrary()
{
    auto c = T.clip;
    Transforms::selectAll (c, false);
    library.push_back (c);
    sendChangeMessage();
}

void BardbarianProcessor::addCurrentToChain()
{
    saveClipToLibrary();
    chain.push_back ({ (int) library.size() - 1, 1 });
    sendChangeMessage();
}

Clip BardbarianProcessor::chainClip() const
{
    std::vector<Clip> clips;
    std::vector<int> reps;
    for (auto& e : chain)
        if (e.clipIndex >= 0 && e.clipIndex < (int) library.size())
        {
            clips.push_back (library[(size_t) e.clipIndex]);
            reps.push_back (e.repeats);
        }
    if (clips.empty()) return {};
    auto c = Transforms::chain (clips, reps);
    Transforms::selectAll (c, false);
    return c;
}

void BardbarianProcessor::buildChainIntoSequencer()
{
    auto c = chainClip();
    if (c.notes.empty() && chain.empty()) return;
    stopChain();
    commitClip (c, true);
}

void BardbarianProcessor::playChain()
{
    auto c = chainClip();
    if (chain.empty()) return;
    playing.store (false);
    if (recording.load()) setRecording (false);
    chainLength = c.lengthBeats;
    auto sp = std::make_shared<const Clip> (c);
    chainRetired.push_back (chainPlayer.getClip());
    if (chainRetired.size() > 16) chainRetired.erase (chainRetired.begin());
    chainPlayer.setClip (sp);
    chainPlayer.seek (0.0);
    chainPlaying.store (true);
    sendChangeMessage();
}

void BardbarianProcessor::stopChain()
{
    chainPlaying.store (false);
    chainPlayer.seek (0.0);
    sendChangeMessage();
}

// ============================================================================ hosting
void BardbarianProcessor::saveKnownPlugins()
{
    if (auto xml = knownPlugins.createXml()) xml->writeTo (knownPluginsFile());
}

bool BardbarianProcessor::loadHostedPlugin (const juce::PluginDescription& d, juce::String& error)
{
    auto& h = T;
    const double sr = getSampleRate() > 0 ? getSampleRate() : 44100.0;
    const int block = getBlockSize() > 0 ? getBlockSize() : 512;
    auto inst = formatManager.createPluginInstance (d, sr, block, error);
    if (inst == nullptr) return false;
    inst->enableAllBuses();
    inst->setRateAndBufferSizeDetails (sr, block);
    inst->prepareToPlay (sr, block);
    {
        const juce::ScopedLock sl (h.hostedLock);
        h.hostBuffer.setSize (juce::jmax (2, inst->getTotalNumInputChannels(), inst->getTotalNumOutputChannels()), block);
        std::swap (h.hosted, inst);
    }
    if (inst != nullptr) inst->releaseResources();
    sendChangeMessage();
    return true;
}

juce::String BardbarianProcessor::randomHostedPreset()
{
    auto* h = T.hosted.get();
    if (h == nullptr) return {};
    const int n = h->getNumPrograms();
    if (n > 1)
    {
        const int k = HostedPresets::pickOther (n, h->getCurrentProgram(), rng);
        {
            const juce::ScopedLock sl (T.hostedLock);
            h->setCurrentProgram (k);
        }
        sendChangeMessage();
        const auto name = h->getProgramName (k).trim();
        return name.isNotEmpty() ? name : "Program " + juce::String (k + 1);
    }
    const auto d = h->getPluginDescription();
    const auto files = HostedPresets::find (d.manufacturerName, d.name, HostedPresets::standardRoots(), juce::File::isAbsolutePath (d.fileOrIdentifier) ? juce::File (d.fileOrIdentifier) : juce::File());
    if (files.isEmpty()) return {};
    const int k = HostedPresets::pickOther (files.size(), files.indexOf (lastHostedPresetFile), rng);
    juce::MemoryBlock mb;
    if (! files[k].loadFileAsData (mb)) return {};
    bool ok = false;
    {
        const juce::ScopedLock sl (T.hostedLock);
        ok = juce::VST3PluginFormat::setStateFromVSTPresetFile (h, mb);
    }
    if (! ok) return {};
    lastHostedPresetFile = files[k];
    sendChangeMessage();
    return files[k].getFileNameWithoutExtension();
}

void BardbarianProcessor::unloadHostedPlugin()
{
    auto& h = T;
    std::unique_ptr<juce::AudioPluginInstance> old;
    {
        const juce::ScopedLock sl (h.hostedLock);
        std::swap (old, h.hosted);
    }
    if (old != nullptr) old->releaseResources();
    sendChangeMessage();
}

juce::AudioProcessorEditor* BardbarianProcessor::createEditor() { return new BardbarianEditor (*this); }

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new BardbarianProcessor(); }
