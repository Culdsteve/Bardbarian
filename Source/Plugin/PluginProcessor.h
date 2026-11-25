#pragma once

#include "OrchestraEngine.h"

#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_audio_basics/juce_audio_basics.h>

#include <atomic>
#include <vector>

class BardbarianProcessor : public juce::AudioProcessor
{
public:
    BardbarianProcessor();
    ~BardbarianProcessor() override = default;

    // AudioProcessor
    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout& layouts) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    using AudioProcessor::processBlock;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return "Bardbarian Orchestra"; }
    bool acceptsMidi() const override { return true; }
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return 6.0; }

    int getNumPrograms() override;
    int getCurrentProgram() override { return currentProgram; }
    void setCurrentProgram (int index) override;
    const juce::String getProgramName (int index) override;
    void changeProgramName (int, const juce::String&) override {}

    void getStateInformation (juce::MemoryBlock& destData) override;
    void setStateInformation (const void* data, int sizeInBytes) override;

    // ---- built-in MIDI file player (used by the standalone app) ----
    bool loadMidiFile (const juce::File& file, juce::String& error);
    void startPlayback();
    void stopPlayback();
    void setLooping (bool shouldLoop) { looping.store (shouldLoop); }
    bool isLooping() const { return looping.load(); }
    bool isPlaying() const { return playing.load(); }
    juce::String getLoadedFileName() const { return loadedName; }
    double getPlaybackPositionSeconds() const;
    double getLoopLengthSeconds() const { return loopSecondsUi.load(); }

    bool isStandalone() const { return wrapperType == wrapperType_Standalone; }

    juce::AudioProcessorValueTreeState apvts;
    static juce::AudioProcessorValueTreeState::ParameterLayout createLayout();
    static juce::String paramId (int instrument, const char* suffix);

private:
    void applyPreset (const bard::Preset& p);
    void pullParameters();
    void collectPlayerEvents (int numSamples);

    bard::OrchestraEngine engine;
    double sr = 48000.0;
    int currentProgram = 0;

    struct InstParamPtrs { std::atomic<float>* level, * pan, * bright, * attack, * release; };
    InstParamPtrs instPtrs[bard::NumInstruments] {};
    std::atomic<float>* reverbSize = nullptr, * reverbMix = nullptr, * master = nullptr;

    // player state
    struct PlayerEvent { double seconds; uint8_t status, d1, d2; };
    std::vector<PlayerEvent> sequence;      // guarded by sequenceLock
    double loopSeconds = 0.0;               // guarded by sequenceLock
    juce::SpinLock sequenceLock;
    std::atomic<bool> playing { false }, looping { true }, startRequested { false }, stopRequested { false };
    std::atomic<double> loopSecondsUi { 0.0 };
    std::atomic<int64_t> playheadSamples { 0 };
    int64_t passStart = 0;
    int passIndex = 0;
    size_t nextEvent = 0;
    juce::String loadedName;

    std::vector<bard::MidiEvent> blockEvents;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (BardbarianProcessor)
};
