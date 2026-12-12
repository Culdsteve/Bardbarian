#include "InstrumentPanel.h"

namespace arp
{
namespace
{
struct ClosableWindow : juce::DocumentWindow
{
    ClosableWindow (const juce::String& name, juce::Colour bg)
        : juce::DocumentWindow (name, bg, juce::DocumentWindow::closeButton) {}
    void closeButtonPressed() override { setVisible (false); }
};
}

InstrumentTemplateBox::InstrumentTemplateBox (BardbarianProcessor& p) : proc (p)
{
    setTextWhenNothingSelected ("Instrument templates...");
    setTooltip ("Instrument templates store the instrument: a built-in orchestra preset, or the loaded VST3 instrument\n"
                "together with their current patch / preset state. Load one to set everything up in one click.");
    onChange = [this] { picked(); };
    refresh();
}

void InstrumentTemplateBox::refresh()
{
    clear (juce::dontSendNotification);
    addItem ("Save current instruments as template...", 1);
    addItem ("Open template folder", 2);
    addSeparator();
    auto files = BardbarianProcessor::instrumentTemplateDir().findChildFiles (juce::File::findFiles, false, "*.bbinst");
    files.sort();
    for (int i = 0; i < files.size(); ++i) addItem (files[i].getFileNameWithoutExtension(), 100 + i);
}

void InstrumentTemplateBox::picked()
{
    const int id = getSelectedId();
    setSelectedId (0, juce::dontSendNotification);
    if (id == 1)
    {
        juce::String def = proc.currentPresetName;
        if (auto* h = proc.getHostedPlugin()) def = h->getName();
        auto* w = new juce::AlertWindow ("Save Instrument Template", "Template name:", juce::MessageBoxIconType::NoIcon);
        w->addTextEditor ("name", def);
        w->addButton ("Save", 1, juce::KeyPress (juce::KeyPress::returnKey));
        w->addButton ("Cancel", 0, juce::KeyPress (juce::KeyPress::escapeKey));
        juce::Component::SafePointer<InstrumentTemplateBox> safe (this);
        w->enterModalState (true, juce::ModalCallbackFunction::create ([safe, w] (int r)
        {
            if (safe == nullptr || r != 1) return;
            const auto name = w->getTextEditorContents ("name").trim();
            if (name.isNotEmpty() && safe->proc.saveInstrumentTemplate (name))
            {
                safe->refresh();
                if (safe->onStatus) safe->onStatus ("Instrument template \"" + name + "\" saved (VST3 state included)");
            }
        }), true);
    }
    else if (id == 2) BardbarianProcessor::instrumentTemplateDir().revealToUser();
    else if (id >= 100)
    {
        auto files = BardbarianProcessor::instrumentTemplateDir().findChildFiles (juce::File::findFiles, false, "*.bbinst");
        files.sort();
        if (id - 100 < files.size() && proc.loadInstrumentTemplate (files[id - 100]))
            if (onStatus) onStatus ("Loaded instrument template " + files[id - 100].getFileNameWithoutExtension());
    }
}

InstrumentPanel::InstrumentPanel (BardbarianProcessor& p) : proc (p)
{
    templates = std::make_unique<InstrumentTemplateBox> (proc);
    templates->onStatus = [this] (const juce::String& s) { if (onStatus) onStatus (s); };
    addAndMakeVisible (*templates);
    addAndMakeVisible (templateLabel);
    for (auto* c : { (juce::Component*) &pluginBox, (juce::Component*) &scanBtn, (juce::Component*) &browseBtn,
                     (juce::Component*) &loadBtn, (juce::Component*) &editorBtn, (juce::Component*) &unloadBtn, (juce::Component*) &status,
                     (juce::Component*) &randomPresetBtn, (juce::Component*) &presetLock })
        addAndMakeVisible (*c);
    status.setFont (juce::Font (juce::FontOptions (15.0f)));
    status.setJustificationType (juce::Justification::topLeft);
    pluginBox.setTextWhenNothingSelected ("Choose a scanned VST3 instrument...");
    pluginBox.setTextWhenNoChoicesAvailable ("No plugins scanned yet - click Scan");

    scanBtn.onClick = [this]
    {
        auto* list = new juce::PluginListComponent (proc.formatManager, proc.knownPlugins,
                                                    proc.knownPluginsFile().getSiblingFile ("ScanDeadMansPedal.txt"), nullptr, true);
        list->setSize (720, 480);
        scanWindow = std::make_unique<ClosableWindow> ("Bardbarian - VST3 Plugins", findColour (juce::ResizableWindow::backgroundColourId));
        scanWindow->setContentOwned (list, true);
        scanWindow->setResizable (true, false);
        scanWindow->setUsingNativeTitleBar (true);
        scanWindow->centreWithSize (720, 480);
        scanWindow->setVisible (true);
        scanWindow->toFront (true);
    };

    browseBtn.onClick = [this]
    {
        chooser = std::make_unique<juce::FileChooser> ("Load a VST3 instrument",
           #if JUCE_MAC
            juce::File ("/Library/Audio/Plug-Ins/VST3"),
           #elif JUCE_WINDOWS
            juce::File ("C:\\Program Files\\Common Files\\VST3"),
           #else
            juce::File::getSpecialLocation (juce::File::userHomeDirectory).getChildFile (".vst3"),
           #endif
            "*.vst3");
        chooser->launchAsync (juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles
                                  | juce::FileBrowserComponent::canSelectDirectories,
            [this] (const juce::FileChooser& fc)
            {
                auto f = fc.getResult();
                if (f == juce::File()) return;
                juce::OwnedArray<juce::PluginDescription> found;
                for (auto* fmt : proc.formatManager.getFormats())
                    if (fmt->fileMightContainThisPluginType (f.getFullPathName()))
                        proc.knownPlugins.scanAndAddFile (f.getFullPathName(), true, found, *fmt);
                if (found.isEmpty()) { status.setText ("No plugin found in " + f.getFileName(), juce::dontSendNotification); return; }
                proc.saveKnownPlugins();
                load (*found.getFirst());
            });
    };

    loadBtn.onClick = [this]
    {
        const int i = pluginBox.getSelectedId() - 1;
        if (i >= 0 && i < listed.size()) load (listed.getReference (i));
    };
    editorBtn.onClick = [this] { openEditor(); };
    randomPresetBtn.setTooltip ("Pick a random preset of the loaded VST3 instrument: one of its own programs, or a .vstpreset\n"
                                "from the standard VST3 preset folders. The lock next to it decides whether the big dice does this too.");
    randomPresetBtn.onClick = [this]
    {
        const auto name = proc.randomHostedPreset();
        if (onStatus) onStatus (name.isNotEmpty() ? "VST3 preset: " + name
                                                  : juce::String ("This VST3 has no programs or .vstpreset files to pick from"));
    };
    presetLock.setTooltip ("Lock the VST3 preset. Unlocked: every roll of the big dice also picks a random preset\n"
                           "of the loaded VST3 instrument. Locked: the dice leaves it alone.");
    presetLock.setToggleState (proc.isLocked ("vstPreset"), juce::dontSendNotification);
    presetLock.onClick = [this] { proc.setLocked ("vstPreset", presetLock.getToggleState()); };
    unloadBtn.onClick = [this]
    {
        pluginWindow.reset();
        proc.unloadHostedPlugin();
        if (onStatus) onStatus ("Using the built-in hybrid synth");
    };

    proc.knownPlugins.addChangeListener (this);
    proc.addChangeListener (this);
    refreshList();
    changeListenerCallback (nullptr);
}

InstrumentPanel::~InstrumentPanel()
{
    proc.knownPlugins.removeChangeListener (this);
    proc.removeChangeListener (this);
    pluginWindow.reset();
}

void InstrumentPanel::refreshList()
{
    listed.clear();
    pluginBox.clear (juce::dontSendNotification);
    int id = 1;
    for (auto& d : proc.knownPlugins.getTypes())
    {
        listed.add (d);
        pluginBox.addItem (d.name + "  -  " + d.manufacturerName + (d.isInstrument ? "" : "  (effect)"), id++);
    }
}

void InstrumentPanel::changeListenerCallback (juce::ChangeBroadcaster* src)
{
    if (src == &proc.knownPlugins) { proc.saveKnownPlugins(); refreshList(); }
    if (auto* h = proc.getHostedPlugin())
        status.setText ("Instrument: VST3  \"" + h->getName() + "\"\nThe generated MIDI drives this plugin; FX chain and Mixer still apply.",
                        juce::dontSendNotification);
    else
        status.setText ("Instrument: built-in Bardbarian orchestra (preset \"" + proc.currentPresetName + "\").\n"
                        "Load a VST3 instrument to play the sequencer with it instead.",
                        juce::dontSendNotification);
    if (templates != nullptr && src == nullptr) templates->refresh();
    editorBtn.setEnabled (proc.getHostedPlugin() != nullptr);
    randomPresetBtn.setEnabled (proc.getHostedPlugin() != nullptr);
    presetLock.setToggleState (proc.isLocked ("vstPreset"), juce::dontSendNotification);
    unloadBtn.setEnabled (proc.getHostedPlugin() != nullptr);
}

void InstrumentPanel::load (const juce::PluginDescription& d)
{
    pluginWindow.reset();
    juce::String err;
    if (proc.loadHostedPlugin (d, err))
    {
        if (onStatus) onStatus ("Loaded VST3 instrument \"" + d.name + "\"");
        openEditor();
    }
    else status.setText ("Could not load " + d.name + ": " + err, juce::dontSendNotification);
}

void InstrumentPanel::openEditor()
{
    auto* h = proc.getHostedPlugin();
    if (h == nullptr) return;
    if (pluginWindow != nullptr) { pluginWindow->setVisible (true); pluginWindow->toFront (true); return; }
    juce::AudioProcessorEditor* content = h->hasEditor() ? h->createEditorIfNeeded() : nullptr;
    if (content == nullptr) content = new juce::GenericAudioProcessorEditor (*h);
    pluginWindow = std::make_unique<ClosableWindow> (h->getName(), juce::Colours::black);
    pluginWindow->setUsingNativeTitleBar (true);
    pluginWindow->setContentOwned (content, true);
    pluginWindow->setResizable (content->isResizable(), false);
    pluginWindow->centreWithSize (juce::jmax (300, content->getWidth()), juce::jmax (200, content->getHeight()));
    pluginWindow->setVisible (true);
}

void InstrumentPanel::paint (juce::Graphics& g)
{
    const auto* lf = dynamic_cast<FantasyLookAndFeel*> (&getLookAndFeel());
    drawSection (g, area, "Instrument", lf ? lf->theme() : Themes::all().front());
}

void InstrumentPanel::resized()
{
    area = getLocalBounds().reduced (6);
    auto r = area.reduced (12).withTrimmedTop (18);
    auto row1 = r.removeFromTop (32);
    pluginBox.setBounds (row1.removeFromLeft (460).reduced (2));
    loadBtn.setBounds (row1.removeFromLeft (130).reduced (2));
    scanBtn.setBounds (row1.removeFromLeft (190).reduced (2));
    browseBtn.setBounds (row1.removeFromLeft (160).reduced (2));
    editorBtn.setBounds (row1.removeFromLeft (170).reduced (2));
    unloadBtn.setBounds (row1.removeFromLeft (170).reduced (2));
    r.removeFromTop (10);
    auto row2 = r.removeFromTop (30);
    templateLabel.setBounds (row2.removeFromLeft (150));
    templates->setBounds (row2.removeFromLeft (340).reduced (2));
    row2.removeFromLeft (24);
    randomPresetBtn.setBounds (row2.removeFromLeft (150).reduced (2));
    presetLock.setBounds (row2.removeFromLeft (28).reduced (2, 1));
    r.removeFromTop (8);
    status.setBounds (r);
}
} // namespace arp
