#pragma once
#include "../PluginProcessor.h"
#include "Widgets.h"

namespace arp
{
/** Clip library + chain builder with chain playback and export.
    The chain is conformed to the first clip's key, scale and BPM. */
class PatternPanel : public juce::Component, private juce::ChangeListener, private juce::Timer
{
public:
    explicit PatternPanel (BardbarianProcessor&);
    ~PatternPanel() override;
    void resized() override;
    void paint (juce::Graphics&) override;
    std::function<void (const juce::String&)> onStatus;
    void refresh();

private:
    struct LibModel : juce::ListBoxModel
    {
        PatternPanel& o;
        explicit LibModel (PatternPanel& p) : o (p) {}
        int getNumRows() override { return (int) o.proc.library.size(); }
        void paintListBoxItem (int row, juce::Graphics&, int w, int h, bool selected) override;
        void listBoxItemDoubleClicked (int row, const juce::MouseEvent&) override;
        juce::var getDragSourceDescription (const juce::SparseSet<int>&) override { return "clips"; }
    };
    struct ChainModel : juce::ListBoxModel
    {
        PatternPanel& o;
        explicit ChainModel (PatternPanel& p) : o (p) {}
        int getNumRows() override { return (int) o.proc.chain.size(); }
        void paintListBoxItem (int row, juce::Graphics&, int w, int h, bool selected) override;
    };

    BardbarianProcessor& proc;
    LibModel libModel { *this };
    ChainModel chainModel { *this };
    juce::ListBox libList { "Library", &libModel }, chainList { "Chain", &chainModel };

    juce::TextButton saveClip { "Save Current Clip" }, loadClip { "Load To Sequencer" }, deleteClip { "Delete" },
                     selectBtn { "Select" }, selectAll { "Select All" }, addToChain { "Add Selected  >>" },
                     up { "Up" }, down { "Down" }, remove { "Remove" }, repPlus { "Repeat +" }, repMinus { "Repeat -" },
                     clearChain { "Clear" }, build { "Build Chain" }, addSeq { "+ Add Sequencer To Chain" };
    IconButton playBtn { IconButton::Play, "Play the pattern chain" }, stopBtn { IconButton::Stop, "Stop the pattern chain" };
    juce::TextButton exportMidiBtn { "MIDI" }, exportMp3Btn { "MP3" }, exportWavBtn { "WAV" };
    MidiDragZone dragZone;
    std::unique_ptr<juce::FileChooser> chooser;
    int playingRow = -1;
    juce::ComboBox keyBox, scaleBox, progBox;
    juce::Slider bpm;
    juce::Label chainInfo;
    juce::Rectangle<int> libArea, chainArea, ctxArea;

    void changeListenerCallback (juce::ChangeBroadcaster*) override { refresh(); }
    void timerCallback() override;
    void applyChainContext();
    void exportChain (const juce::String& ext);
};
} // namespace arp
