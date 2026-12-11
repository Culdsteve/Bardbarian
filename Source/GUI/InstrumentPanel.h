#pragma once
#include "../PluginProcessor.h"
#include "Widgets.h"

namespace arp
{
/** Save / load instrument templates: the built-in orchestra preset or the VST3 instrument + patch. */
class InstrumentTemplateBox : public juce::ComboBox
{
public:
    explicit InstrumentTemplateBox (BardbarianProcessor&);
    void refresh();
    std::function<void (const juce::String&)> onStatus;
private:
    BardbarianProcessor& proc;
    void picked();
};

/** Choose between the built-in hybrid synth and a hosted VST3 instrument for the sequencer. */
class InstrumentPanel : public juce::Component, private juce::ChangeListener
{
public:
    explicit InstrumentPanel (BardbarianProcessor&);
    ~InstrumentPanel() override;
    void resized() override;
    void paint (juce::Graphics&) override;
    std::function<void (const juce::String&)> onStatus;

private:
    BardbarianProcessor& proc;
    std::unique_ptr<InstrumentTemplateBox> templates;
    juce::Label templateLabel { {}, "Instrument template:" };
    juce::ComboBox pluginBox;
    juce::TextButton scanBtn { "Scan / Manage VST3..." }, browseBtn { "Load .vst3 File..." }, loadBtn { "Load Selected" },
                     editorBtn { "Open Plugin Editor" }, unloadBtn { "Use Built-in Synth" }, randomPresetBtn { "Random Preset" };
    LockButton presetLock;   // closed: the big dice keeps the VST3's preset
    juce::Label status;
    juce::Rectangle<int> area;
    std::unique_ptr<juce::FileChooser> chooser;
    std::unique_ptr<juce::DocumentWindow> pluginWindow, scanWindow;
    juce::Array<juce::PluginDescription> listed;

    void refreshList();
    void changeListenerCallback (juce::ChangeBroadcaster*) override;
    void load (const juce::PluginDescription&);
    void openEditor();
};
} // namespace arp
