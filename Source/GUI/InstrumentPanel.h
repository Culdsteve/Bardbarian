#pragma once
#include "../PluginProcessor.h"
#include "Widgets.h"

namespace arp
{
/** Save / load instrument templates: both hands' built-in synth presets and VST3 instruments + patches. */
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

/** Choose between the built-in hybrid synth and a hosted VST3 instrument for one hand. */
class InstrumentPanel : public juce::Component, private juce::ChangeListener
{
public:
    InstrumentPanel (BardbarianProcessor&, int hand = 0, bool compact = false);
    ~InstrumentPanel() override;
    void resized() override;
    void paint (juce::Graphics&) override;
    std::function<void (const juce::String&)> onStatus;

private:
    BardbarianProcessor& proc;
    const int hand;
    const bool compact;
    std::unique_ptr<InstrumentTemplateBox> templates;
    juce::Label templateLabel { {}, "Instrument template:" };
    juce::ComboBox pluginBox;
    juce::TextButton scanBtn { "Scan / Manage VST3..." }, browseBtn { "Load .vst3 File..." }, loadBtn { "Load Selected" },
                     editorBtn { "Open Plugin Editor" }, unloadBtn { "Use Built-in Synth" };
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
