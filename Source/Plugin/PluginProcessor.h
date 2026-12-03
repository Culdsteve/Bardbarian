#pragma once

#include "AudioExport.h"
#include "Composer.h"
#include "OrchestraEngine.h"

#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_audio_basics/juce_audio_basics.h>

#include <atomic>
#include <functional>
#include <memory>
#include <vector>

/** A generated loop prepared for the audio thread. Immutable once published. */
struct PlaySequence
{
    std::vector<bard::TimedEvent> events;   // sorted by time
    double loopSeconds = 0.0;
    double loopQuarters = 0.0;
    struct TempoSeg { double seconds, quarters, bpm; };
    std::vector<TempoSeg> tempo;
    double secondsToQuarters (double s) const;
};

class BardbarianProcessor : public juce::AudioProcessor, public juce::ChangeBroadcaster
{
public:
    BardbarianProcessor();
    ~BardbarianProcessor() override;

    // AudioProcessor
    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout& layouts) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    using AudioProcessor::processBlock;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return "Bardbarian"; }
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

    // ---- composer (message thread) ----
    bard::GenSettings getGenSettings() const;
    void setGenSettings (const bard::GenSettings& s) { genSettings = s; }
    void generate();                      // compose with the current settings and publish (sends a change message)
    void generateWithNewSeed();
    bard::GenResult getCurrent() const;   // copy of the current loop
    juce::String getSummary() const;
    juce::String suggestedName() const;

    // ---- playback ----
    void startPreview();
    void stopPreview();
    bool isPreviewing() const { return previewing.load(); }
    void setSyncToHost (bool b) { syncToHost.store (b); }
    bool isSyncToHost() const { return syncToHost.load(); }
    bool isFollowingHost() const { return followingHost.load(); }
    /** Playhead inside the loop in quarter notes, or -1 when nothing plays. */
    double getPlayheadQuarters() const { return playheadQuarters.load(); }
    double getPlayheadSeconds() const { return playheadSeconds.load(); }

    // ---- MIDI input ----
    void setInputRouting (int r) { inputRouting.store (r); }
    int getInputRouting() const { return inputRouting.load(); }

    // ---- export ----
    juce::File writeTempMidi (int trackIndex);   // for drag and drop; -1 = all tracks
    bool exportMidi (const juce::File& f, int trackIndex, juce::String& error);
    /** Renders the loop on a background thread (loop-ready) and writes WAV (24-bit) or MP3 (320 kbps).
        done() is called on the message thread. */
    void startAudioExport (const juce::File& f, bool mp3, std::function<void (bool, juce::String)> done);
    bool isExporting() const { return exporting.load(); }
    float getExportProgress() const { return exportProgress.load(); }

    static juce::String paramId (int instrument, const char* suffix);
    juce::AudioProcessorValueTreeState apvts;

private:
    static juce::AudioProcessorValueTreeState::ParameterLayout createLayout();
    void pullParameters();
    void applyPreset (const bard::Preset& p);
    std::array<bard::InstrumentParams, bard::NumInstruments> currentInstrumentParams() const;
    bard::GlobalParams currentGlobalParams() const;
    void publish (const bard::GenResult& r);
    void collectSequenceEvents (int numSamples);
    void emitWindow (const PlaySequence& seq, double from, double to, bool byQuarters, int numSamples, double unitsPerSample);

    bard::OrchestraEngine engine;
    double sr = 48000.0;
    int currentProgram = 0;

    struct InstPtrs { std::atomic<float>* p[9] {}; };
    InstPtrs instPtrs[bard::NumInstruments];
    std::atomic<float>* reverbSize = nullptr;
    std::atomic<float>* reverbMix = nullptr;
    std::atomic<float>* master = nullptr;

    // composer state (message thread)
    bard::GenSettings genSettings;
    bard::GenResult current;
    mutable juce::CriticalSection currentLock;

    // sequence hand-over
    juce::SpinLock seqLock;
    std::shared_ptr<const PlaySequence> published;          // written under seqLock
    std::shared_ptr<const PlaySequence> active;             // audio thread only
    std::vector<std::shared_ptr<const PlaySequence>> graveyard;   // freed on the message thread
    std::atomic<bool> newSequence { false };

    // playback state (audio thread)
    std::atomic<bool> previewing { false }, startRequested { false }, stopRequested { false };
    std::atomic<bool> syncToHost { true }, followingHost { false };
    std::atomic<int> inputRouting { -1 };
    std::atomic<double> playheadQuarters { -1.0 }, playheadSeconds { 0.0 };
    double previewPos = 0.0;            // seconds into the loop
    double lastHostPpq = -1.0;
    bool hostWasPlaying = false;
    std::vector<bard::MidiEvent> blockEvents;

    // export
    std::unique_ptr<juce::ThreadPool> exportPool;
    std::atomic<bool> exporting { false }, cancelExport { false };
    std::atomic<float> exportProgress { 0.0f };

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (BardbarianProcessor)
};
