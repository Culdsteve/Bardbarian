#pragma once
#include "PluginProcessor.h"
#include "GUI/Themes.h"

class MainView;

/** Scalable editor: the whole UI is laid out at a fixed base size and scaled with an affine transform. */
class BardbarianEditor : public juce::AudioProcessorEditor
{
public:
    static constexpr int baseW = 1600, baseH = 1000;

    explicit BardbarianEditor (BardbarianProcessor&);
    ~BardbarianEditor() override;
    void resized() override;
    void paint (juce::Graphics&) override;

    void setScale (float s);
    void toggleMaximize();
    void applyTheme (const juce::String& name);
    arp::FantasyLookAndFeel& getLnf() { return lnf; }

private:
    BardbarianProcessor& proc;
    arp::FantasyLookAndFeel lnf;
    std::unique_ptr<MainView> view;
    juce::Rectangle<int> restoreBounds;
    float restoreScale = 1.0f;
    bool maximized = false;
    juce::TooltipWindow tooltips { this, 600 };

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (BardbarianEditor)
};
