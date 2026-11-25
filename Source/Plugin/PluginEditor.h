#pragma once

#include "PluginProcessor.h"

#include <juce_gui_basics/juce_gui_basics.h>

class BardLookAndFeel : public juce::LookAndFeel_V4
{
public:
    BardLookAndFeel();
    void drawRotarySlider (juce::Graphics&, int x, int y, int w, int h, float pos,
                           float startAngle, float endAngle, juce::Slider&) override;
};

class KnobWithLabel : public juce::Component
{
public:
    KnobWithLabel (juce::AudioProcessorValueTreeState& state, const juce::String& paramId, const juce::String& caption);
    void resized() override;

    juce::Slider slider;
    juce::Label label;

private:
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> attachment;
};

class InstrumentPanel : public juce::Component
{
public:
    InstrumentPanel (BardbarianProcessor& p, int instrumentIndex);
    void paint (juce::Graphics&) override;
    void resized() override;

private:
    juce::String title, subtitle;
    std::unique_ptr<KnobWithLabel> level, pan, bright, attack, release;
};

class BardbarianEditor : public juce::AudioProcessorEditor, private juce::Timer
{
public:
    explicit BardbarianEditor (BardbarianProcessor&);
    ~BardbarianEditor() override;

    void paint (juce::Graphics&) override;
    void resized() override;

private:
    void timerCallback() override;
    void chooseAndPlay();

    BardbarianProcessor& proc;
    BardLookAndFeel lnf;

    juce::ComboBox presetBox;
    juce::Label presetLabel;
    juce::TextButton loadPlayButton { "Load MIDI and Play" }, playButton { "Play" }, stopButton { "Stop" };
    juce::ToggleButton loopToggle { "Loop" };
    juce::Label fileLabel, positionLabel;
    std::unique_ptr<juce::FileChooser> chooser;

    juce::OwnedArray<InstrumentPanel> panels;
    std::unique_ptr<KnobWithLabel> reverbSize, reverbMix, master;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (BardbarianEditor)
};
