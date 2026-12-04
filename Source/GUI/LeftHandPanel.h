#pragma once
#include "../PluginProcessor.h"
#include "Widgets.h"
#include "InstrumentPanel.h"

namespace arp
{
/** The Left Hand tab: its own generator settings (matching the right hand), synth preset and VST3. */
class LeftHandPanel : public juce::Component, private juce::ChangeListener
{
public:
    explicit LeftHandPanel (BardbarianProcessor&);
    ~LeftHandPanel() override;
    void resized() override;
    void paint (juce::Graphics&) override;
    std::function<void (const juce::String&)> onStatus;

private:
    BardbarianProcessor& proc;
    ParamToggle onBtn, chordBtn;
    LockButton lhLock;
    juce::Label lockLabel { {}, "Keep (lock)" };
    juce::ComboBox modeBox, styleBox, chordTypeBox, presetBox;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment> chordTypeAtt;
    LabeledKnob density, range, rest, octave, level;
    juce::TextButton newBtn { "New Left Hand" }, editBtn { "Edit Left Hand" }, prevBtn { "<" }, nextBtn { ">" }, randomBtn { "Random Preset" };
    InstrumentPanel vst;
    InstrumentTemplateBox templates;
    juce::Rectangle<int> genArea, soundArea;
    std::vector<SynthPreset> presets;
    bool syncing = false;

    void refreshStyles();
    void loadPreset (int index);
    void changeListenerCallback (juce::ChangeBroadcaster*) override;
    void status (const juce::String& s) { if (onStatus) onStatus (s); }
};
} // namespace arp
