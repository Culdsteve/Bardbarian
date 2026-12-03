#pragma once

#include "PluginProcessor.h"
#include "ScoreView.h"

#include <juce_gui_basics/juce_gui_basics.h>

class BardLookAndFeel : public juce::LookAndFeel_V4
{
public:
    BardLookAndFeel();
    void drawRotarySlider (juce::Graphics&, int x, int y, int w, int h, float pos,
                           float startAngle, float endAngle, juce::Slider&) override;
    void drawButtonBackground (juce::Graphics&, juce::Button&, const juce::Colour&, bool over, bool down) override;
};

class KnobWithLabel : public juce::Component
{
public:
    KnobWithLabel (const juce::String& caption);
    void attach (juce::AudioProcessorValueTreeState& state, const juce::String& paramId);
    void setCaption (const juce::String& c) { label.setText (c, juce::dontSendNotification); }
    void resized() override;

    juce::Slider slider;
    juce::Label label;

private:
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> attachment;
};

/** A titled, rounded panel. */
class Panel : public juce::Component
{
public:
    explicit Panel (const juce::String& t) : title (t) {}
    void paint (juce::Graphics&) override;
    juce::String title;
};

class BardbarianEditor : public juce::AudioProcessorEditor,
                         private juce::Timer,
                         private juce::ChangeListener
{
public:
    explicit BardbarianEditor (BardbarianProcessor&);
    ~BardbarianEditor() override;

    void paint (juce::Graphics&) override;
    void resized() override;

private:
    void timerCallback() override;
    void changeListenerCallback (juce::ChangeBroadcaster*) override;
    void pushSettings();          // UI -> processor
    void pullSettings();          // processor -> UI
    void forge (bool newSeed);
    void selectInstrument (int i);
    void exportFile (int kind);   // 0 MIDI, 1 WAV, 2 MP3

    BardbarianProcessor& proc;
    BardLookAndFeel lnf;
    juce::TooltipWindow tooltips { this, 600 };

    // header
    juce::ComboBox presetBox;

    // composer
    Panel composerPanel { "THE COMPOSER" };
    juce::ComboBox styleBox, keyBox, modeBox;
    juce::Label styleLabel, keyLabel, modeLabel, styleInfo;
    juce::Slider tempoSlider, lengthSlider, intensitySlider;
    juce::Label tempoLabel, lengthLabel, intensityLabel, seedLabel;
    juce::TextEditor seedEditor;
    juce::ToggleButton choirToggle { "Choir" }, percToggle { "Percussion" }, accelToggle { "Accelerando" };
    juce::TextButton forgeButton { "FORGE A LOOP" }, diceButton { "New seed + forge" };

    // score + transport
    ScoreView scoreView;
    juce::Label summaryLabel, positionLabel, statusLabel;
    juce::TextButton playButton { "Play" }, stopButton { "Stop" };
    juce::ToggleButton syncToggle { "Follow DAW transport" };
    juce::TextButton midiButton { "Export MIDI..." }, wavButton { "Export WAV..." }, mp3Button { "Export MP3..." };
    DragChip dragChip;
    std::unique_ptr<juce::FileChooser> chooser;

    // synth
    Panel synthPanel { "HYBRID SYNTH" };
    juce::OwnedArray<juce::TextButton> instButtons;
    juce::OwnedArray<KnobWithLabel> instKnobs;
    std::unique_ptr<KnobWithLabel> reverbSize, reverbMix, master;
    juce::ComboBox routingBox;
    juce::Label routingLabel, instInfo;
    int selected = 0;

    bool updating = false;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (BardbarianEditor)
};
