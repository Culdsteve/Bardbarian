#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_audio_utils/juce_audio_utils.h>
#include "Engine/Generator.h"
#include "Engine/Transforms.h"
#include "Engine/ArpPlayer.h"
#include "Engine/HybridSynth.h"
#include "Engine/SynthPresets.h"
#include "Engine/FxChain.h"
#include "Engine/OfflineRenderer.h"

namespace IDs
{
    inline const juce::String density   = "g_density";
    inline const juce::String range     = "g_range";
    inline const juce::String speed     = "g_speed";
    inline const juce::String length    = "g_length";
    inline const juce::String rest      = "g_rest";
    inline const juce::String loopEnd   = "g_loopEnd";
    inline const juce::String sound     = "p_sound";
    inline const juce::String fx        = "p_fx";
    inline const juce::String loop      = "p_loop";
    inline const juce::String chord     = "p_chord";
    inline const juce::String chordType = "p_chordType";
    inline const juce::String hostSync  = "p_hostSync";
    inline const juce::String strumType = "p_strumType";
    inline const juce::String strum     = "p_strum";
    inline const juce::String strumVary = "p_strumVary";
    inline const juce::String octave    = "p_octave";
    inline const juce::String restart   = "p_restart";
    // left hand
    inline const juce::String lhOn        = "lh_on";
    inline const juce::String lhDensity   = "lh_density";
    inline const juce::String lhRange     = "lh_range";
    inline const juce::String lhRest      = "lh_rest";
    inline const juce::String lhOctave    = "lh_octave";
    inline const juce::String lhChord     = "lh_chord";
    inline const juce::String lhChordType = "lh_chordType";
    inline const juce::String lhLevel     = "lh_level";
}

struct ChainEntry { int clipIndex = 0; int repeats = 1; };

enum Hand { RightHand = 0, LeftHand = 1 };

class BardbarianProcessor : public juce::AudioProcessor,
                            public juce::ChangeBroadcaster,
                            private juce::Timer,
                            private juce::AudioProcessorValueTreeState::Listener
{
public:
    BardbarianProcessor();
    ~BardbarianProcessor() override;

    // ---- AudioProcessor
    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override;
    bool isBusesLayoutSupported (const BusesLayout&) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }
    const juce::String getName() const override { return "Bardbarian"; }
    bool acceptsMidi() const override { return true; }
    bool producesMidi() const override { return true; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return 8.0; }
    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram (int) override {}
    const juce::String getProgramName (int) override { return "Default"; }
    void changeProgramName (int, const juce::String&) override {}
    void getStateInformation (juce::MemoryBlock&) override;
    void setStateInformation (const void*, int) override;

    juce::AudioProcessorValueTreeState apvts;
    juce::MidiKeyboardState keyboardState;

    // ---- hands: which one the sequencer edits
    int getActiveHand() const { return activeHand; }
    void setActiveHand (int h);
    bool isLeftHandOn() const { return apvts.getRawParameterValue (IDs::lhOn)->load() > 0.5f; }

    // ---- clip & history (message thread). hand = -1 means the active hand.
    const arp::Clip& getClip (int hand = -1) const { return H (hand).clip; }
    void commitClip (arp::Clip c, bool pushUndo = true, int hand = -1);
    void updateClipNoUndo (arp::Clip c, int hand = -1);  // live edits while dragging
    void beginEditGesture();                              // snapshot for undo before a drag
    bool canUndo() const { return H().historyIndex > 0; }
    bool canRedo() const { return H().historyIndex < (int) H().history.size() - 1; }
    void undo();
    void redo();

    // ---- generator
    arp::GenParams genParams (int hand) const;
    void generateNew (bool newSeed = true);            // right hand (+ matching left hand)
    void regenerateFromKnobs();
    void generateLeftHand (bool newSeed);
    void makeVariation();
    void rollDice();
    /** Switch to a Bardbarian music style: context, figures, presets and densities (locks respected). */
    void setSaga (int saga, bool regenerate = true);
    int getSaga() const { return hands[RightHand]->clip.saga; }
    void setGenMode (arp::GenMode m, int hand = RightHand) { hands[(size_t) hand]->genMode = m; }
    arp::GenMode getGenMode (int hand = RightHand) const { return hands[(size_t) hand]->genMode; }
    void setGenStyle (int s, int hand = RightHand) { hands[(size_t) hand]->genStyle = s; }
    int getGenStyle (int hand = RightHand) const { return hands[(size_t) hand]->genStyle; }

    // locks: keys like "key", "scale", "density", "vel", "gate", "lh"; true = protected from dice
    bool isLocked (const juce::String& k) const { return locks.count (k) > 0 && locks.at (k); }
    void setLocked (const juce::String& k, bool v) { locks[k] = v; }

    // ---- velocity / gate randomise (active hand, selected or all)
    void randomizeVelocities();
    void randomizeGates();

    // ---- transport
    std::atomic<bool> playing { false }, recording { false };
    void setPlaying (bool);
    /** Stop pauses; pressing it again while stopped returns to the beginning. */
    void stopPressed();
    void seek (double beat);
    void setRecording (bool);
    void panic() { panicRequested.store (true); }
    double getPlayheadBeat() const { return hands[0]->player.getPlayheadBeat(); }
    /** Audition a note on the active hand's instrument without going through the arp. */
    void previewNote (int pitch, bool on);
    bool recLoop = false, recOverdub = false;
    /** Notes captured so far in the current take for the active hand. */
    const std::vector<arp::Note>& getRecordPreview() const { return H().recPreview; }
    int getRecordPreviewVersion() const { return recPreviewVersion; }
    std::array<bool, 128> getActiveOutNotes() const { return H().player.getActiveOut(); }
    float getOutputLevel() const { return outLevel.load(); }
    bool snapRecording = true;

    // ---- synth presets & templates
    void applySynthPreset (const arp::SynthPreset&);          // right hand (APVTS)
    void applyLeftPreset (const arp::SynthPreset&);           // left hand
    arp::SynthPreset currentSynthAsPreset (const juce::String& name) const;
    juce::String currentPresetName { "Thunder Horns" }, currentPresetCategory { "Brass" };
    juce::String leftPresetName { "Thunder Low Strings" }, leftPresetCategory { "Percussion" };
    void applyEqPreset (int index);
    void randomSynthPreset (const juce::String& category = {});
    void randomLeftPreset();

    bool saveInstrumentTemplate (const juce::String& name);
    bool loadInstrumentTemplate (const juce::File&);
    bool saveFxTemplate (const juce::String& name);
    bool loadFxTemplate (const juce::File&);
    static juce::File instrumentTemplateDir() { return arp::ClipIO::userSubDir ("Instrument Templates"); }
    static juce::File fxTemplateDir()         { return arp::ClipIO::userSubDir ("FX Templates"); }
    static juce::File presetDir()             { return arp::ClipIO::userSubDir ("Presets"); }

    // ---- whole-state presets (named after the clip)
    bool savePreset (const juce::File&);
    bool loadPreset (const juce::File&);

    // ---- export ("what you hear": chords, strum, octave, gate baked in)
    int exportKey = -1;       // -1 = original, 0..11 = C..B
    int exportOctave = 0;     // -2..+2
    std::vector<arp::Clip> bakedClips (int passes = 1) const;         // [right, left?] transposed for export
    std::vector<arp::Clip> bakeClips (const arp::Clip& right, const arp::Clip& left, int passes) const;
    juce::String exportBaseName() const;                               // "D Lydian 90bpm - Name"
    bool exportMidi (const juce::File&);
    bool exportAudio (const juce::File&, int passes, double tailSeconds);
    juce::File writeTempMidiForDrag();
    /** Render both hands (built-in synth or hosted VST3) + FX + mixer. Thread-safe w.r.t. the UI. */
    juce::AudioBuffer<float> renderAudio (const std::vector<arp::Clip>& baked, double tailSeconds);

    // ---- batch
    struct BatchItem { arp::Clip right, left; };
    /** Fresh random right + matching left hand (thread-safe: reads only atomics and `context`). */
    BatchItem makeRandomPair (const arp::Clip& context, juce::Random&, bool dice) const;
    /** Bakes and writes one batch item; returns the base file name used, or empty on failure. */
    juce::String exportItem (const BatchItem&, const juce::File& folder, bool midi, bool mp3, bool wav);

    // ---- pattern section
    std::vector<arp::Clip> library;
    std::vector<ChainEntry> chain;
    void saveClipToLibrary();
    void buildChainIntoSequencer();

    // ---- editing / import
    void clearAll();
    bool importMidi (const juce::File&, juce::String& error);

    // ---- mixer
    void applyMixerPreset (int index);
    int currentMixerPreset = arp::Mixer::defaultPreset();
    float getCompReductionDb() const { return fxChain.getMixer().getCompReductionDb(); }
    float getLimiterReductionDb() const { return fxChain.getMixer().getLimiterReductionDb(); }

    // ---- hosted VST3 instruments (one slot per hand)
    juce::AudioPluginFormatManager formatManager;
    juce::KnownPluginList knownPlugins;
    bool loadHostedPlugin (const juce::PluginDescription&, juce::String& error, int hand = RightHand);
    void unloadHostedPlugin (int hand = RightHand);
    juce::AudioPluginInstance* getHostedPlugin (int hand = RightHand) const { return hands[(size_t) hand]->hosted.get(); }
    juce::File knownPluginsFile() const { return arp::ClipIO::userDir().getChildFile ("KnownPlugins.xml"); }
    void saveKnownPlugins();

    // ---- UI state persisted with the session
    juce::String themeName { "Bronze Age" };
    float uiScale = 1.0f;

    arp::SynthParams synthParamsSnapshot() const;
    arp::SynthParams leftSynthParams() const;
    arp::FxParams fxParamsSnapshot() const;
    arp::ArpPlayer::Settings playerSettings (int hand, bool transport) const;

private:
    struct HandState
    {
        arp::Clip clip;
        std::vector<arp::Clip> history;
        int historyIndex = -1;
        std::vector<std::shared_ptr<const arp::Clip>> retired;
        arp::ArpPlayer player;
        arp::HybridSynth synth;
        arp::GenMode genMode = arp::GenMode::Arp;
        int genStyle = 0;
        juce::int64 seed = 1;
        std::vector<arp::RecEvent> recEvents;
        std::vector<arp::Note> recPreview;
        double recStartPos = 0;
        std::unique_ptr<juce::AudioPluginInstance> hosted;
        juce::CriticalSection hostedLock;
        juce::AudioBuffer<float> hostBuffer, mixBuffer;
        juce::MidiBuffer midi, hostedMidi;
    };
    std::array<std::unique_ptr<HandState>, 2> hands;
    int activeHand = RightHand;
    HandState& H (int hand = -1) { return *hands[(size_t) (hand < 0 ? activeHand : juce::jlimit (0, 1, hand))]; }
    const HandState& H (int hand = -1) const { return *hands[(size_t) (hand < 0 ? activeHand : juce::jlimit (0, 1, hand))]; }

    void timerCallback() override;
    void parameterChanged (const juce::String&, float) override;
    void pushClipToAudio (int hand);
    void syncLeftContext();
    arp::Clip postProcess (arp::Clip, int hand, juce::int64 seed) const;
    static void adoptContext (arp::Clip& left, const arp::Clip& right);
    void replaceCurrent (int hand, arp::Clip c);   // change without a new undo step
    void diceContext (arp::Clip&, juce::Random&) const;
    juce::AudioBuffer<float> renderHostedPart (const arp::Clip& baked, int hand, double sr, double tail);
    juce::ValueTree extraState() const;
    void restoreExtraState (const juce::ValueTree&);
    juce::ValueTree hostedState (int hand) const;
    void restoreHosted (const juce::ValueTree&, int hand);

    static juce::AudioProcessorValueTreeState::ParameterLayout createLayout();

    std::map<juce::String, bool> locks;
    juce::Random rng;

    arp::FxChain fxChain;
    std::atomic<bool> panicRequested { false };
    std::atomic<float> outLevel { 0 };
    juce::MidiBuffer inMidi, outMidi;

    std::vector<std::pair<std::atomic<float>*, float arp::SynthParams::*>> synthRaw;
    std::vector<std::pair<std::atomic<float>*, float arp::FxParams::*>> fxRaw;

    // left-hand built-in synth parameters (not APVTS): swapped under a spin lock
    arp::SynthParams leftParams, leftParamsAudio;
    juce::SpinLock leftParamsLock;

    // recording
    bool wasRecordingUi = false;
    int recPreviewVersion = 0;
    struct TakeNote { arp::Note note; double onBeat; double strum; };
    std::vector<TakeNote> takeNotes (int hand, double nowBeat) const;
    void finishRecording();
    juce::MidiMessageCollector previewCollector;
    juce::MidiBuffer previewMidi;

    std::atomic<bool> regenPending { false }, lhRegenPending { false };
    std::atomic<juce::uint32> lastKnobChange { 0 };

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (BardbarianProcessor)
};
