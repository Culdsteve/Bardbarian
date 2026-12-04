#include "PluginProcessor.h"
#include "PluginEditor.h"
#include "Engine/NameGenerator.h"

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

    // 1.2: rests, loop end, left hand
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
    layout.add (std::make_unique<juce::AudioParameterBool> (juce::ParameterID { IDs::lhOn, 1 }, "Left Hand On", true));
    layout.add (std::make_unique<juce::AudioParameterFloat> (juce::ParameterID { IDs::lhDensity, 1 }, "LH Density", juce::NormalisableRange<float> (0.0f, 1.0f), 0.4f, pct));
    layout.add (std::make_unique<juce::AudioParameterFloat> (juce::ParameterID { IDs::lhRange, 1 }, "LH Range", juce::NormalisableRange<float> (0.0f, 1.0f), 0.2f,
        juce::AudioParameterFloatAttributes().withStringFromValueFunction ([] (float v, int) { return juce::String (arp::Generator::rangeOctaves (v)) + " oct"; })));
    layout.add (std::make_unique<juce::AudioParameterFloat> (juce::ParameterID { IDs::lhRest, 1 }, "LH Rest", juce::NormalisableRange<float> (0.0f, 1.0f), 0.15f, pct));
    layout.add (std::make_unique<juce::AudioParameterInt> (juce::ParameterID { IDs::lhOctave, 1 }, "LH Octave", -3, 3, -1,
        juce::AudioParameterIntAttributes().withStringFromValueFunction ([] (int v, int) { return (v > 0 ? "+" : "") + juce::String (v) + " oct"; })));
    layout.add (std::make_unique<juce::AudioParameterBool> (juce::ParameterID { IDs::lhChord, 1 }, "LH Play As Chord", false));
    layout.add (std::make_unique<juce::AudioParameterChoice> (juce::ParameterID { IDs::lhChordType, 1 }, "LH Chord Type", chordNames, 0));
    layout.add (std::make_unique<juce::AudioParameterFloat> (juce::ParameterID { IDs::lhLevel, 1 }, "LH Level", juce::NormalisableRange<float> (-24.0f, 6.0f), -3.0f,
        juce::AudioParameterFloatAttributes().withStringFromValueFunction ([] (float v, int) { return juce::String (v, 1) + " dB"; })));
    addDescParams (layout, SynthParams::descriptors());
    addDescParams (layout, FxParams::descriptors());
    return layout;
}

namespace
{
const juce::StringArray& regenIds()   { static const juce::StringArray a { IDs::density, IDs::range, IDs::length, IDs::rest, IDs::loopEnd }; return a; }
const juce::StringArray& lhRegenIds() { static const juce::StringArray a { IDs::lhDensity, IDs::lhRange, IDs::lhRest }; return a; }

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
    for (auto& h : hands) h = std::make_unique<HandState>();
    bindRaw (apvts, SynthParams::descriptors(), synthRaw);
    bindRaw (apvts, FxParams::descriptors(), fxRaw);
    for (auto& id : regenIds()) apvts.addParameterListener (id, this);
    for (auto& id : lhRegenIds()) apvts.addParameterListener (id, this);

    formatManager.addDefaultFormats();
    if (auto xml = juce::XmlDocument::parse (knownPluginsFile()))
        knownPlugins.recreateFromXml (*xml);

    rng.setSeedRandomly();
    auto& R = *hands[RightHand];
    auto& L = *hands[LeftHand];
    R.seed = rng.nextInt64() & 0x7fffffff;
    L.seed = rng.nextInt64() & 0x7fffffff;
    // first impression: the Forge March (12/8 + 10/8, G minor, horns over a gear ostinato)
    Generator::applySaga (R.clip, 0);
    const auto& sd = Generator::sagaDefaults (0);
    R.genMode = sd.rhMode;
    R.genStyle = sd.rhStyle;
    L.genMode = sd.lhMode;
    L.genStyle = sd.lhStyle;
    currentPresetName = sd.rhPreset;
    leftPresetName = sd.lhPreset;
    leftParams = defaultsOf (SynthParams::descriptors());
    if (auto* p = findFactoryPreset (currentPresetName)) applySynthPreset (*p);
    if (auto* p = findFactoryPreset (leftPresetName)) applyLeftPreset (*p);
    applyMixerPreset (Mixer::defaultPreset());
    regenPending.store (false);
    lhRegenPending.store (false);
    generateNew (false);
    startTimerHz (30);
}

BardbarianProcessor::~BardbarianProcessor()
{
    stopTimer();
    for (auto& id : regenIds()) apvts.removeParameterListener (id, this);
    for (auto& id : lhRegenIds()) apvts.removeParameterListener (id, this);
    for (auto& h : hands)
    {
        const juce::ScopedLock sl (h->hostedLock);
        h->hosted.reset();
    }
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
    for (auto& hp : hands)
    {
        auto& h = *hp;
        h.synth.prepare (sr, block);
        h.player.prepare (sr);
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
}

void BardbarianProcessor::releaseResources()
{
    for (auto& h : hands)
    {
        const juce::ScopedLock sl (h->hostedLock);
        if (h->hosted != nullptr) h->hosted->releaseResources();
    }
}

SynthParams BardbarianProcessor::synthParamsSnapshot() const
{
    SynthParams p;
    for (auto& r : synthRaw) p.*(r.second) = r.first->load();
    return p;
}

SynthParams BardbarianProcessor::leftSynthParams() const
{
    const juce::SpinLock::ScopedLockType sl (leftParamsLock);
    return leftParams;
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

    auto clipPtr = hands[RightHand]->player.getClip();
    double bpm = clipPtr ? clipPtr->bpm : 90.0;
    bool transport = playing.load();
    const bool follow = apvts.getRawParameterValue (IDs::hostSync)->load() > 0.5f;
    if (follow && wrapperType != juce::AudioProcessor::wrapperType_Standalone)
        if (auto* ph = getPlayHead())
            if (auto pos = ph->getPosition())
            {
                if (auto b = pos->getBpm()) bpm = *b;
                if (pos->getIsPlaying()) transport = true;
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

    // piano-roll key previews go straight to the active hand's instrument, never through the arp
    previewMidi.clear();
    previewCollector.removeNextBlockOfMessages (previewMidi, n);

    const bool lhOn = isLeftHandOn();
    const bool rec = recording.load();
    const bool sound = apvts.getRawParameterValue (IDs::sound)->load() > 0.5f;
    {
        const juce::SpinLock::ScopedTryLockType tl (leftParamsLock);
        if (tl.isLocked()) leftParamsAudio = leftParams;
    }

    for (int hi = 0; hi < 2; ++hi)
    {
        auto& h = *hands[(size_t) hi];
        const bool on = hi == RightHand || lhOn;
        h.midi.clear();
        if (on) h.midi.addEvents (inMidi, 0, n, 0);
        auto st = playerSettings (hi, transport && on);
        st.recording = rec && on;
        h.player.process (h.midi, n, bpm, st);
        if (doPanic)
        {
            h.player.allNotesOff (h.midi, 0);
            h.synth.allNotesOff (0, false);
        }
        if (hi == activeHand && ! previewMidi.isEmpty()) h.midi.addEvents (previewMidi, 0, n, 0);

        if (h.mixBuffer.getNumSamples() < n) h.mixBuffer.setSize (2, n, false, false, true);
        for (int c = 0; c < 2; ++c) h.mixBuffer.clear (c, 0, n);

        bool usedHosted = false;
        {
            const juce::ScopedTryLock tl (h.hostedLock);
            if (tl.isLocked() && h.hosted != nullptr)
            {
                usedHosted = true;
                h.hostedMidi.clear();
                if (sound) h.hostedMidi.addEvents (h.midi, 0, n, 0);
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
            h.synth.setParams (hi == RightHand ? synthParamsSnapshot() : leftParamsAudio);
            h.synth.renderNextBlock (h.mixBuffer, h.midi, 0, n);
        }
        if (sound)
        {
            const float g = hi == LeftHand ? juce::Decibels::decibelsToGain (apvts.getRawParameterValue (IDs::lhLevel)->load()) : 1.0f;
            for (int c = 0; c < 2; ++c) buffer.addFrom (c, 0, h.mixBuffer, c, 0, n, g);
        }

        // MIDI out: right hand on channel 1, left hand on channel 2
        for (const auto meta : h.midi)
        {
            auto m = meta.getMessage();
            if (hi == LeftHand && m.getChannel() > 0) m.setChannel (2);
            midi.addEvent (m, meta.samplePosition);
        }
    }

    if (hands[RightHand]->player.consumeSinglePassFinished())
        playing.store (false);
    hands[LeftHand]->player.consumeSinglePassFinished();

    fxChain.process (buffer, fxParamsSnapshot(), bpm, apvts.getRawParameterValue (IDs::fx)->load() > 0.5f);
    outLevel.store (juce::jmax (outLevel.load() * 0.9f, buffer.getMagnitude (0, n)));
}

ArpPlayer::Settings BardbarianProcessor::playerSettings (int hand, bool transport) const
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
    if (hand == LeftHand)
    {
        st.chordMode = get (IDs::lhChord) > 0.5f;
        st.chordType = (int) get (IDs::lhChordType);
        st.octave = (int) std::round (get (IDs::lhOctave));
    }
    else
    {
        st.chordMode = get (IDs::chord) > 0.5f;
        st.chordType = (int) get (IDs::chordType);
        st.octave = (int) std::round (get (IDs::octave));
    }
    return st;
}

void BardbarianProcessor::previewNote (int pitch, bool on)
{
    if (pitch < 0 || pitch > 127) return;
    auto m = on ? juce::MidiMessage::noteOn (1, pitch, 0.8f) : juce::MidiMessage::noteOff (1, pitch);
    m.setTimeStamp (juce::Time::getMillisecondCounterHiRes() * 0.001);
    previewCollector.addMessageToQueue (m);
}

void BardbarianProcessor::setActiveHand (int h)
{
    activeHand = juce::jlimit (0, 1, h);
    ++recPreviewVersion;
    sendChangeMessage();
}

// ============================================================================ clip & history
void BardbarianProcessor::pushClipToAudio (int hand)
{
    auto& h = H (hand);
    auto sp = std::make_shared<const Clip> (h.clip);
    h.retired.push_back (h.player.getClip());
    if (h.retired.size() > 32) h.retired.erase (h.retired.begin());
    h.player.setClip (sp);
    sendChangeMessage();
}

void BardbarianProcessor::adoptContext (Clip& c, const Clip& r)
{
    if (c.key != r.key || c.scaleIndex != r.scaleIndex) Transforms::conformTo (c, r.key, r.scaleIndex);
    c.bpm = r.bpm;
    c.sig = r.sig;
    c.saga = r.saga;
    c.progression = r.progression;
    c.lengthBeats = r.lengthBeats;
    c.clampToLength();
}

void BardbarianProcessor::syncLeftContext()
{
    auto& L = *hands[LeftHand];
    const auto& R = hands[RightHand]->clip;
    Clip c = L.clip;
    adoptContext (c, R);
    if (c.sameContent (L.clip) && c.bpm == L.clip.bpm && c.lengthBeats == L.clip.lengthBeats && c.key == L.clip.key
        && c.scaleIndex == L.clip.scaleIndex && c.progression == L.clip.progression
        && c.sig == L.clip.sig && c.saga == L.clip.saga)
        return;
    replaceCurrent (LeftHand, c);
}

void BardbarianProcessor::replaceCurrent (int hand, Clip c)
{
    auto& h = H (hand);
    h.clip = std::move (c);
    if (h.historyIndex >= 0 && h.historyIndex < (int) h.history.size()) h.history[(size_t) h.historyIndex] = h.clip;
    else { h.history = { h.clip }; h.historyIndex = 0; }
    pushClipToAudio (hand);
}

void BardbarianProcessor::commitClip (Clip c, bool pushUndo, int hand)
{
    if (hand < 0) hand = activeHand;
    auto& h = H (hand);
    if (hand == LeftHand) adoptContext (c, hands[RightHand]->clip);
    c.clampToLength();
    h.clip = std::move (c);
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
    pushClipToAudio (hand);
    if (hand == RightHand) syncLeftContext();
}

void BardbarianProcessor::updateClipNoUndo (Clip c, int hand)
{
    if (hand < 0) hand = activeHand;
    H (hand).clip = std::move (c);
    pushClipToAudio (hand);
}

void BardbarianProcessor::beginEditGesture()
{
    auto& h = H();
    if (h.historyIndex >= 0 && h.historyIndex < (int) h.history.size())
        h.history[(size_t) h.historyIndex] = h.clip;
}

void BardbarianProcessor::undo()
{
    if (! canUndo()) return;
    auto& h = H();
    h.clip = h.history[(size_t) --h.historyIndex];
    if (activeHand == LeftHand) adoptContext (h.clip, hands[RightHand]->clip);
    pushClipToAudio (activeHand);
    if (activeHand == RightHand) syncLeftContext();
}

void BardbarianProcessor::redo()
{
    if (! canRedo()) return;
    auto& h = H();
    h.clip = h.history[(size_t) ++h.historyIndex];
    if (activeHand == LeftHand) adoptContext (h.clip, hands[RightHand]->clip);
    pushClipToAudio (activeHand);
    if (activeHand == RightHand) syncLeftContext();
}

// ============================================================================ generator
GenParams BardbarianProcessor::genParams (int hand) const
{
    auto get = [this] (const juce::String& id) { return apvts.getRawParameterValue (id)->load(); };
    const auto& h = *hands[(size_t) juce::jlimit (0, 1, hand)];
    GenParams g;
    g.mode = h.genMode;
    g.style = h.genStyle;
    g.density = get (hand == LeftHand ? IDs::lhDensity : IDs::density);
    g.range = get (hand == LeftHand ? IDs::lhRange : IDs::range);
    g.lengthBars = (int) get (IDs::length);
    g.seed = h.seed;
    return g;
}

Clip BardbarianProcessor::postProcess (Clip c, int hand, juce::int64 seed) const
{
    const float rest = apvts.getRawParameterValue (hand == LeftHand ? IDs::lhRest : IDs::rest)->load();
    Generator::applyRests (c, rest, seed);
    Generator::applyLoopEnd (c, apvts.getRawParameterValue (IDs::loopEnd)->load() * c.beatsPerBar());
    return c;
}

void BardbarianProcessor::generateNew (bool newSeed)
{
    auto& R = *hands[RightHand];
    if (newSeed) R.seed = rng.nextInt64() & 0x7fffffff;
    commitClip (postProcess (Generator::generate (R.clip, genParams (RightHand)), RightHand, R.seed), true, RightHand);
    if (! isLocked ("lh")) generateLeftHand (newSeed);
}

void BardbarianProcessor::generateLeftHand (bool newSeed)
{
    auto& L = *hands[LeftHand];
    if (newSeed) L.seed = rng.nextInt64() & 0x7fffffff;
    auto c = Generator::generateLeftHand (hands[RightHand]->clip, genParams (LeftHand), 1);
    commitClip (postProcess (c, LeftHand, L.seed), true, LeftHand);
}

void BardbarianProcessor::regenerateFromKnobs()
{
    // Same seed => density/range/length/rest changes reshape the current idea instead of replacing it.
    auto& R = *hands[RightHand];
    auto c = postProcess (Generator::generate (R.clip, genParams (RightHand)), RightHand, R.seed);
    c.name = R.clip.name;
    commitClip (c, true, RightHand);
    if (! isLocked ("lh")) generateLeftHand (false);
}

void BardbarianProcessor::makeVariation()
{
    commitClip (Generator::variation (H().clip, rng));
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
        c.progression = Theory::parseProgression (r.nextFloat() < 0.5f ? juce::String (d.progression) : presets[r.nextInt (juce::jmin (12, presets.size()))]);
    }
}

void BardbarianProcessor::setSaga (int saga, bool regenerate)
{
    auto& R = *hands[RightHand];
    auto& L = *hands[LeftHand];
    Clip c = R.clip;
    Generator::applySaga (c, saga, [this] (const juce::String& k) { return isLocked (k); });
    const auto& d = Generator::sagaDefaults (saga);
    if (! isLocked ("mode"))  R.genMode = d.rhMode;
    if (! isLocked ("style")) R.genStyle = R.genMode == d.rhMode ? d.rhStyle : 0;
    if (! isLocked ("density")) setParamValue (apvts, IDs::density, d.density);
    if (! isLocked ("lh"))
    {
        L.genMode = d.lhMode;
        L.genStyle = d.lhStyle;
        setParamValue (apvts, IDs::lhDensity, d.lhDensity);
    }
    if (! isLocked ("instrument"))
    {
        if (R.hosted == nullptr) if (auto* p = findFactoryPreset (d.rhPreset)) applySynthPreset (*p);
        if (L.hosted == nullptr && ! isLocked ("lh")) if (auto* p = findFactoryPreset (d.lhPreset)) applyLeftPreset (*p);
    }
    regenPending.store (false);
    lhRegenPending.store (false);
    R.clip = c;
    if (regenerate) generateNew (true);
    else commitClip (c, true, RightHand);
}

void BardbarianProcessor::rollDice()
{
    auto r = [this] (float lo, float hi) { return lo + rng.nextFloat() * (hi - lo); };
    auto& R = *hands[RightHand];
    auto& L = *hands[LeftHand];
    Clip c = R.clip;
    diceContext (c, rng);
    const auto& sd = Generator::sagaDefaults (c.saga);
    if (! isLocked ("mode"))   R.genMode = rng.nextFloat() < 0.55f ? GenMode::Arp : GenMode::Motif;
    if (! isLocked ("style"))  R.genStyle = rng.nextInt (Generator::stylesFor (R.genMode).size());
    else                       R.genStyle = juce::jlimit (0, Generator::stylesFor (R.genMode).size() - 1, R.genStyle);
    if (! isLocked ("mode") && ! isLocked ("style") && rng.nextFloat() < 0.4f) { R.genMode = sd.rhMode; R.genStyle = sd.rhStyle; }
    if (! isLocked ("density")) setParamValue (apvts, IDs::density, r (0.25f, 0.9f));
    if (! isLocked ("range"))   setParamValue (apvts, IDs::range, r (0.1f, 0.8f));
    if (! isLocked ("rest"))    setParamValue (apvts, IDs::rest, rng.nextFloat() < 0.5f ? 0.0f : r (0.05f, 0.4f));
    if (! isLocked ("speed"))
    {
        static const float speeds[] = { 1.0f, 1.0f, 1.0f, 1.0f, 0.5f, 2.0f };
        setParamValue (apvts, IDs::speed, speeds[rng.nextInt (6)]);
    }
    if (! isLocked ("length"))
    {
        static const int bars[] = { 2, 4, 4, 4, 8 };
        setParamValue (apvts, IDs::length, (float) bars[rng.nextInt (5)]);
    }
    if (! isLocked ("chordType")) setParamValue (apvts, IDs::chordType, (float) rng.nextInt ((int) Theory::chordTypes().size()));
    if (! isLocked ("instrument") && R.hosted == nullptr)
    {
        if (rng.nextFloat() < 0.5f) { if (auto* p = findFactoryPreset (sd.rhPreset)) applySynthPreset (*p); }
        else randomSynthPreset();
    }
    if (! isLocked ("lh"))
    {
        L.genMode = rng.nextFloat() < 0.8f ? GenMode::Arp : GenMode::Motif;
        L.genStyle = rng.nextInt (Generator::stylesFor (L.genMode).size());
        if (rng.nextFloat() < 0.4f) { L.genMode = sd.lhMode; L.genStyle = sd.lhStyle; }
        setParamValue (apvts, IDs::lhDensity, r (0.2f, 0.65f));
        setParamValue (apvts, IDs::lhRange, r (0.0f, 0.45f));
        setParamValue (apvts, IDs::lhRest, r (0.0f, 0.35f));
        if (! isLocked ("instrument") && L.hosted == nullptr)
        {
            if (rng.nextFloat() < 0.5f) { if (auto* p = findFactoryPreset (sd.lhPreset)) applyLeftPreset (*p); }
            else randomLeftPreset();
        }
    }

    regenPending.store (false); // we regenerate right now
    lhRegenPending.store (false);
    R.clip = c;
    generateNew (true);

    // velocity / gate lanes are re-rolled too, unless locked
    for (int hi = 0; hi < 2; ++hi)
    {
        if (hi == LeftHand && isLocked ("lh")) continue;
        Clip x = H (hi).clip;
        Transforms::selectAll (x, false);
        if (! isLocked ("vel"))  Transforms::randomizeVelocities (x, rng);
        if (! isLocked ("gate")) Transforms::randomizeGates (x, rng);
        replaceCurrent (hi, x);
    }
}

void BardbarianProcessor::randomizeVelocities()
{
    Clip c = H().clip;
    Transforms::randomizeVelocities (c, rng);
    commitClip (c);
}

void BardbarianProcessor::randomizeGates()
{
    Clip c = H().clip;
    Transforms::randomizeGates (c, rng);
    commitClip (c);
}

void BardbarianProcessor::parameterChanged (const juce::String& id, float)
{
    if (lhRegenIds().contains (id)) lhRegenPending.store (true);
    else regenPending.store (true);
    lastKnobChange.store (juce::Time::getMillisecondCounter());
}

void BardbarianProcessor::timerCallback()
{
    if ((regenPending.load() || lhRegenPending.load()) && juce::Time::getMillisecondCounter() - lastKnobChange.load() > 120)
    {
        const bool right = regenPending.exchange (false);
        const bool left = lhRegenPending.exchange (false);
        if (right) regenerateFromKnobs();
        else if (left) generateLeftHand (false);
    }

    if (recording.load())
    {
        bool any = false;
        for (auto& h : hands)
            h->player.recordFifo.drain ([&h, &any] (const RecEvent& e) { h->recEvents.push_back (e); any = true; });
        for (int hi = 0; hi < 2; ++hi)
        {
            auto& h = H (hi);
            if (any || ! h.recPreview.empty())
            {
                h.recPreview.clear();
                for (auto& t : takeNotes (hi, hands[RightHand]->player.getRecordBeat()))
                {
                    auto nn = t.note;
                    nn.start += t.strum;
                    h.recPreview.push_back (nn);
                }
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
    const double b = juce::jlimit (0.0, juce::jmax (0.0, hands[RightHand]->clip.lengthBeats), beat);
    for (auto& h : hands) h->player.seek (b);
}

void BardbarianProcessor::setRecording (bool r)
{
    if (r)
    {
        for (auto& h : hands)
        {
            h->recEvents.clear();
            h->recPreview.clear();
            h->player.recordFifo.drain ([] (const RecEvent&) {});
            h->recStartPos = h->player.getPlayheadBeat();
            if (h->recStartPos >= h->clip.lengthBeats - 1.0e-6) h->recStartPos = 0;
        }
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

std::vector<BardbarianProcessor::TakeNote> BardbarianProcessor::takeNotes (int hand, double nowBeat) const
{
    const auto& h = H (hand);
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
    for (auto& h : hands)
    {
        h->player.recordFifo.drain ([&h] (const RecEvent& e) { h->recEvents.push_back (e); });
        for (auto& e : h->recEvents) last = juce::jmax (last, e.beat);
    }
    std::array<std::vector<TakeNote>, 2> takes;
    for (int hi = 0; hi < 2; ++hi)
    {
        takes[(size_t) hi] = takeNotes (hi, last);
        H (hi).recEvents.clear();
        H (hi).recPreview.clear();
    }
    ++recPreviewVersion;
    if (takes[0].empty() && takes[1].empty()) { sendChangeMessage(); return; }

    const double speed = juce::jmax (0.0625, (double) apvts.getRawParameterValue (IDs::speed)->load());
    const Clip& R = hands[RightHand]->clip;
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
        // A linear take becomes a new clip (both hands), trimmed to the bar so it starts musically.
        double first = 1e9;
        for (auto& tk : takes) for (auto& t : tk) first = juce::jmin (first, t.note.start);
        const double shift = std::floor (first / bpb) * bpb;
        double maxEnd = 0;
        for (auto& tk : takes) for (auto& t : tk) maxEnd = juce::jmax (maxEnd, t.note.start - shift + t.strum + t.note.length);
        const double len = juce::jmax (bpb, std::ceil (maxEnd / bpb - 0.02) * bpb);
        Clip rc = R;
        rc.lengthBeats = len;
        if (! takes[0].empty()) rc.notes = toNotes (takes[0], shift, len, false);
        rc.name = NameGenerator::generate (rc, rng) + " (Take)";
        commitClip (rc, true, RightHand);
        if (! takes[1].empty())
        {
            Clip lc = hands[LeftHand]->clip;
            lc.notes = toNotes (takes[1], shift, len, false);
            lc.name = rc.name;
            commitClip (lc, true, LeftHand);
        }
        library.push_back (hands[RightHand]->clip);
        sendChangeMessage();
        return;
    }

    double newLen = R.lengthBeats;
    if (! recLoop)
    {
        // Linear overdub: the clip grows if the take runs past its end.
        double maxEnd = 0;
        for (auto& tk : takes) for (auto& t : tk) maxEnd = juce::jmax (maxEnd, t.note.start + t.strum + t.note.length);
        newLen = juce::jmax (newLen, std::ceil (maxEnd / bpb - 0.02) * bpb);
    }

    for (int hi : { RightHand, LeftHand })
    {
        auto take = takes[(size_t) hi];
        if (take.empty()) continue;
        if (recLoop && ! recOverdub)
        {
            // Replace: keep the most recent loop's worth of notes.
            const double window = newLen / speed;
            take.erase (std::remove_if (take.begin(), take.end(), [&] (const TakeNote& t) { return t.onBeat < last - window - 1.0e-6; }), take.end());
        }
        Clip c = H (hi).clip;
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
        commitClip (c, true, hi);
    }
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

void BardbarianProcessor::applyLeftPreset (const SynthPreset& p)
{
    auto sp = defaultsOf (SynthParams::descriptors());
    applyValues (sp, SynthParams::descriptors(), p.values);
    {
        const juce::SpinLock::ScopedLockType sl (leftParamsLock);
        leftParams = sp;
    }
    leftPresetName = p.name;
    leftPresetCategory = p.category;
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

void BardbarianProcessor::randomLeftPreset()
{
    static const juce::StringArray lowCats { "Strings", "Percussion", "Brass", "Tutti", "Strings", "Percussion" };
    applyLeftPreset (SynthPresets::randomIntelligent (rng, lowCats[rng.nextInt (lowCats.size())]));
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

static juce::ValueTree leftSynthTree (const SynthParams& sp, const juce::String& name, const juce::String& category)
{
    juce::ValueTree v ("LEFTSYNTH");
    for (auto& kv : collectValues (sp, SynthParams::descriptors())) v.setProperty (kv.first, kv.second, nullptr);
    v.setProperty ("presetName", name, nullptr);
    v.setProperty ("presetCategory", category, nullptr);
    return v;
}

static SynthPreset leftPresetFromTree (const juce::ValueTree& v)
{
    SynthPreset p;
    for (int i = 0; i < v.getNumProperties(); ++i)
    {
        auto id = v.getPropertyName (i).toString();
        if (id.startsWith ("s_")) p.values[id] = (float) (double) v.getProperty (id);
    }
    p.name = v.getProperty ("presetName", "Left Hand").toString();
    p.category = v.getProperty ("presetCategory", "User").toString();
    return p;
}

juce::ValueTree BardbarianProcessor::hostedState (int hand) const
{
    const auto& h = H (hand);
    if (h.hosted == nullptr) return {};
    juce::ValueTree v ("HOSTED");
    v.setProperty ("hand", hand, nullptr);
    if (auto xml = h.hosted->getPluginDescription().createXml())
        v.setProperty ("desc", xml->toString(), nullptr);
    juce::MemoryBlock mb;
    h.hosted->getStateInformation (mb);
    v.setProperty ("state", mb.toBase64Encoding(), nullptr);
    return v;
}

void BardbarianProcessor::restoreHosted (const juce::ValueTree& v, int hand)
{
    auto xml = juce::XmlDocument::parse (v.getProperty ("desc").toString());
    if (xml == nullptr) return;
    juce::PluginDescription d;
    if (! d.loadFromXml (*xml)) return;
    juce::String err;
    if (! loadHostedPlugin (d, err, hand)) return;
    juce::MemoryBlock mb;
    mb.fromBase64Encoding (v.getProperty ("state").toString());
    auto& h = H (hand);
    const juce::ScopedLock sl (h.hostedLock);
    if (h.hosted != nullptr && mb.getSize() > 0) h.hosted->setStateInformation (mb.getData(), (int) mb.getSize());
}

bool BardbarianProcessor::saveInstrumentTemplate (const juce::String& name)
{
    auto v = paramsSubset (apvts, "s_", "INSTRUMENT_TEMPLATE");
    v.setProperty ("version", 2, nullptr);
    v.setProperty ("templateName", name, nullptr);
    v.setProperty ("presetName", currentPresetName, nullptr);
    v.setProperty ("category", currentPresetCategory, nullptr);
    v.appendChild (leftSynthTree (leftSynthParams(), leftPresetName, leftPresetCategory), nullptr);
    for (int hi = 0; hi < 2; ++hi)
    {
        auto hs = hostedState (hi);
        if (hs.isValid()) v.appendChild (hs, nullptr);
    }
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
    auto left = v.getChildWithName ("LEFTSYNTH");
    if (left.isValid()) applyLeftPreset (leftPresetFromTree (left));
    if ((int) v.getProperty ("version", 1) >= 2)
    {
        // 1.2 templates carry the VST3 instruments (and their patches) of both hands
        for (int hi = 0; hi < 2; ++hi)
        {
            juce::ValueTree hv;
            for (auto c : v)
                if (c.hasType ("HOSTED") && (int) c.getProperty ("hand", 0) == hi) hv = c;
            if (hv.isValid()) restoreHosted (hv, hi);
            else unloadHostedPlugin (hi);
        }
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

// ============================================================================ state
juce::ValueTree BardbarianProcessor::extraState() const
{
    const auto& R = *hands[RightHand];
    const auto& L = *hands[LeftHand];
    juce::ValueTree v ("EXTRA");
    v.setProperty ("genMode", (int) R.genMode, nullptr);
    v.setProperty ("format", 3, nullptr);
    v.setProperty ("genStyle", R.genStyle, nullptr);
    v.setProperty ("seed", (juce::int64) R.seed, nullptr);
    v.setProperty ("lhGenMode", (int) L.genMode, nullptr);
    v.setProperty ("lhGenStyle", L.genStyle, nullptr);
    v.setProperty ("lhSeed", (juce::int64) L.seed, nullptr);
    v.setProperty ("activeHand", activeHand, nullptr);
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
    juce::StringArray lk;
    for (auto& kv : locks) if (kv.second) lk.add (kv.first);
    v.setProperty ("locks", lk.joinIntoString (","), nullptr);

    auto cur = R.clip.toValueTree();
    cur.setProperty ("role", "current", nullptr);
    v.appendChild (cur, nullptr);
    auto left = L.clip.toValueTree();
    left.setProperty ("role", "left", nullptr);
    v.appendChild (left, nullptr);
    v.appendChild (leftSynthTree (leftSynthParams(), leftPresetName, leftPresetCategory), nullptr);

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

    for (int hi = 0; hi < 2; ++hi)
    {
        auto hs = hostedState (hi);
        if (hs.isValid()) v.appendChild (hs, nullptr);
    }
    return v;
}

void BardbarianProcessor::restoreExtraState (const juce::ValueTree& v)
{
    auto& R = *hands[RightHand];
    auto& L = *hands[LeftHand];
    R.genMode = (GenMode) (int) v.getProperty ("genMode", 0);
    R.genStyle = v.getProperty ("genStyle", 0);
    R.seed = (juce::int64) v.getProperty ("seed", 1);
    L.genMode = (GenMode) (int) v.getProperty ("lhGenMode", 0);
    L.genStyle = v.getProperty ("lhGenStyle", 0);
    L.seed = (juce::int64) v.getProperty ("lhSeed", (juce::int64) R.seed + 17);
    activeHand = juce::jlimit (0, 1, (int) v.getProperty ("activeHand", 0));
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
    locks.clear();
    for (auto& k : juce::StringArray::fromTokens (v.getProperty ("locks", "").toString(), ",", ""))
        if (k.isNotEmpty()) locks[k] = true;

    juce::ValueTree leftClip;
    for (auto c : v)
        if (c.hasType ("CLIP"))
        {
            if (c.getProperty ("role").toString() == "left") leftClip = c;
            else commitClip (Clip::fromValueTree (c), true, RightHand);
        }
    if (leftClip.isValid()) commitClip (Clip::fromValueTree (leftClip), true, LeftHand);
    else generateLeftHand (false);   // a 1.0 / 1.1 session: give it a matching left hand

    auto ls = v.getChildWithName ("LEFTSYNTH");
    if (ls.isValid()) applyLeftPreset (leftPresetFromTree (ls));

    library.clear();
    for (auto c : v.getChildWithName ("LIBRARY")) library.push_back (Clip::fromValueTree (c));
    chain.clear();
    for (auto e : v.getChildWithName ("CHAIN"))
        chain.push_back ({ (int) e.getProperty ("i", 0), (int) e.getProperty ("r", 1) });

    for (auto c : v)
        if (c.hasType ("HOSTED")) restoreHosted (c, juce::jlimit (0, 1, (int) c.getProperty ("hand", 0)));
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
    lhRegenPending.store (false);
    restoreExtraState (root.getChildWithName ("EXTRA"));
    regenPending.store (false);
    lhRegenPending.store (false);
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
std::vector<Clip> BardbarianProcessor::bakeClips (const Clip& right, const Clip& left, int passes) const
{
    std::vector<Clip> out;
    out.push_back (OfflineRenderer::bake (right, playerSettings (RightHand, true), passes));
    if (isLeftHandOn() && ! left.notes.empty())
        out.push_back (OfflineRenderer::bake (left, playerSettings (LeftHand, true), passes));
    for (auto& c : out) Transforms::transposeForExport (c, exportKey, exportOctave);
    return out;
}

std::vector<Clip> BardbarianProcessor::bakedClips (int passes) const
{
    return bakeClips (hands[RightHand]->clip, hands[LeftHand]->clip, passes);
}

juce::String BardbarianProcessor::exportBaseName() const
{
    Clip c = hands[RightHand]->clip;
    c.notes.clear();
    Transforms::transposeForExport (c, exportKey, 0);
    return ClipIO::exportBaseName (c);
}

bool BardbarianProcessor::exportMidi (const juce::File& f)
{
    return ClipIO::writeMidiTracks (bakedClips (1), f);
}

juce::File BardbarianProcessor::writeTempMidiForDrag()
{
    auto dir = juce::File::getSpecialLocation (juce::File::tempDirectory).getChildFile ("BardbarianDrag");
    dir.createDirectory();
    auto f = dir.getChildFile (ClipIO::safeFileName (exportBaseName()) + ".mid");
    exportMidi (f);
    return f;
}

juce::AudioBuffer<float> BardbarianProcessor::renderHostedPart (const Clip& baked, int hand, double sr, double tail)
{
    auto& h = H (hand);
    const juce::ScopedLock sl (h.hostedLock); // the audio thread outputs silence for this hand meanwhile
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

juce::AudioBuffer<float> BardbarianProcessor::renderAudio (const std::vector<Clip>& baked, double tail)
{
    const double sr = getSampleRate() > 0 ? getSampleRate() : 44100.0;
    std::vector<juce::AudioBuffer<float>> parts;
    std::vector<float> gains;
    for (size_t i = 0; i < baked.size() && i < 2; ++i)
    {
        const int hand = (int) i;
        if (H (hand).hosted != nullptr) parts.push_back (renderHostedPart (baked[i], hand, sr, tail));
        else parts.push_back (OfflineRenderer::renderDry (baked[i], hand == LeftHand ? leftSynthParams() : synthParamsSnapshot(), sr, tail));
        gains.push_back (hand == LeftHand ? apvts.getRawParameterValue (IDs::lhLevel)->load() : 0.0f);
    }
    auto mix = OfflineRenderer::mixAndMaster (parts, gains, fxParamsSnapshot(), baked.empty() ? 90.0 : baked[0].bpm, sr,
                                              apvts.getRawParameterValue (IDs::fx)->load() > 0.5f);
    // With the mixer on, its limiter already sets the final level; otherwise normalise.
    if (apvts.getRawParameterValue ("fx_mxOn")->load() < 0.5f) OfflineRenderer::normalise (mix, -1.0f);
    return mix;
}

bool BardbarianProcessor::exportAudio (const juce::File& f, int passes, double tail)
{
    const double sr = getSampleRate() > 0 ? getSampleRate() : 44100.0;
    auto audio = renderAudio (bakedClips (passes), tail);
    return OfflineRenderer::writeAudioFile (audio, sr, f);
}

// ============================================================================ batch
BardbarianProcessor::BatchItem BardbarianProcessor::makeRandomPair (const Clip& context, juce::Random& r, bool dice) const
{
    auto rr = [&r] (float lo, float hi) { return lo + r.nextFloat() * (hi - lo); };
    Clip ctx = context;
    ctx.notes.clear();
    auto g = genParams (RightHand);
    auto lg = genParams (LeftHand);
    g.seed = r.nextInt64() & 0x7fffffff;
    lg.seed = r.nextInt64() & 0x7fffffff;
    if (dice)
    {
        diceContext (ctx, r);
        if (! isLocked ("mode"))    g.mode = r.nextFloat() < 0.55f ? GenMode::Arp : GenMode::Motif;
        if (! isLocked ("style"))   g.style = r.nextInt (Generator::stylesFor (g.mode).size());
        g.style = juce::jlimit (0, Generator::stylesFor (g.mode).size() - 1, g.style);
        if (! isLocked ("density")) g.density = rr (0.25f, 0.9f);
        if (! isLocked ("range"))   g.range = rr (0.1f, 0.8f);
        if (! isLocked ("length"))  { static const int bars[] = { 2, 4, 4, 4, 8 }; g.lengthBars = bars[r.nextInt (5)]; }
        if (! isLocked ("lh"))
        {
            lg.mode = r.nextFloat() < 0.7f ? GenMode::Arp : GenMode::Motif;
            lg.style = r.nextInt (Generator::stylesFor (lg.mode).size());
            lg.density = rr (0.2f, 0.65f);
            lg.range = rr (0.0f, 0.45f);
        }
        lg.style = juce::jlimit (0, Generator::stylesFor (lg.mode).size() - 1, lg.style);
    }
    BatchItem item;
    item.right = postProcess (Generator::generate (ctx, g), RightHand, g.seed);
    item.left = postProcess (Generator::generateLeftHand (item.right, lg, 1), LeftHand, lg.seed);
    if (dice)
    {
        for (auto* c : { &item.right, &item.left })
        {
            if (! isLocked ("vel"))  Transforms::randomizeVelocities (*c, r);
            if (! isLocked ("gate")) Transforms::randomizeGates (*c, r);
        }
    }
    return item;
}

juce::String BardbarianProcessor::exportItem (const BatchItem& item, const juce::File& folder, bool midi, bool mp3, bool wav)
{
    auto baked = bakeClips (item.right, item.left, 1);
    if (baked.empty()) return {};
    const auto base = ClipIO::safeFileName (ClipIO::exportBaseName (baked[0]));
    // one unique stem for every file type of this item
    juce::String stem = base;
    for (int i = 2; folder.getChildFile (stem + ".mid").exists() || folder.getChildFile (stem + ".mp3").exists()
                    || folder.getChildFile (stem + ".wav").exists(); ++i)
        stem = base + " (" + juce::String (i) + ")";
    bool ok = true;
    if (midi) ok = ClipIO::writeMidiTracks (baked, folder.getChildFile (stem + ".mid")) && ok;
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
    auto c = H().clip;
    c.notes.clear();
    commitClip (c);
}

bool BardbarianProcessor::importMidi (const juce::File& f, juce::String& error)
{
    juce::FileInputStream in (f);
    juce::MidiFile mf;
    if (! in.openedOk() || ! mf.readFrom (in, true)) { error = "Could not read " + f.getFileName(); return false; }
    auto imported = Clip::fromMidiFile (mf, f.getFileNameWithoutExtension());
    if (imported.notes.empty()) { error = f.getFileName() + " has no notes"; return false; }

    Clip c = H().clip;   // keep key, scale, progression, grid
    c.name = imported.name;
    c.notes = imported.notes;
    if (activeHand == RightHand)
    {
        c.sig = imported.sig;
        c.bpm = juce::jlimit (30.0, 240.0, imported.bpm);
        c.lengthBeats = juce::jlimit (c.beatsPerBar(), c.beatsPerBar() * 64.0, imported.lengthBeats);
    }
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
    auto c = hands[RightHand]->clip;
    Transforms::selectAll (c, false);
    library.push_back (c);
    sendChangeMessage();
}

void BardbarianProcessor::buildChainIntoSequencer()
{
    std::vector<Clip> clips;
    std::vector<int> reps;
    for (auto& e : chain)
        if (e.clipIndex >= 0 && e.clipIndex < (int) library.size())
        {
            clips.push_back (library[(size_t) e.clipIndex]);
            reps.push_back (e.repeats);
        }
    if (clips.empty()) return;
    commitClip (Transforms::chain (clips, reps), true, RightHand);
    if (! isLocked ("lh")) generateLeftHand (false);
}

// ============================================================================ hosting
void BardbarianProcessor::saveKnownPlugins()
{
    if (auto xml = knownPlugins.createXml()) xml->writeTo (knownPluginsFile());
}

bool BardbarianProcessor::loadHostedPlugin (const juce::PluginDescription& d, juce::String& error, int hand)
{
    auto& h = H (hand);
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

void BardbarianProcessor::unloadHostedPlugin (int hand)
{
    auto& h = H (hand);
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
