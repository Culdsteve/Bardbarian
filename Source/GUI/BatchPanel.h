#pragma once
#include "../PluginProcessor.h"
#include "Widgets.h"

namespace arp
{
/** Batch tab: generate N random files (each hand's settings), plus export key / octave for every export. */
class BatchPanel : public juce::Component, private juce::ChangeListener
{
public:
    explicit BatchPanel (BardbarianProcessor&);
    ~BatchPanel() override;
    void resized() override;
    void paint (juce::Graphics&) override;
    std::function<void (const juce::String&)> onStatus;

private:
    class Job;
    BardbarianProcessor& proc;
    juce::Label countLabel { {}, "Number of files" }, typeLabel { {}, "File type" }, keyLabel { {}, "Export key" },
                octLabel { {}, "Export octave" }, folderLabel, info;
    juce::ComboBox countBox, typeBox, keyBox, octBox;
    juce::TextButton diceBtn { "DICE EACH FILE" }, chooseBtn { "Choose Folder..." }, openBtn { "Open Folder" },
                     generateBtn { "Generate Batch" };
    juce::File folder;
    juce::Rectangle<int> batchArea, exportArea;
    std::unique_ptr<juce::FileChooser> chooser;
    std::unique_ptr<Job> job;

    void start();
    void finished (int written, int requested, bool cancelled);
    void changeListenerCallback (juce::ChangeBroadcaster*) override;
    void status (const juce::String& s) { if (onStatus) onStatus (s); }
};
} // namespace arp
