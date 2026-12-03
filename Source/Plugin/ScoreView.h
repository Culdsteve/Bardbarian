#pragma once

#include "PluginProcessor.h"

#include <juce_gui_basics/juce_gui_basics.h>

/** Piano-roll overview of the generated loop: one lane per instrument, bar lines, section names,
    and the playhead. Drag a lane's name to drop that part into a DAW, or drag the roll for all parts. */
class ScoreView : public juce::Component, public juce::SettableTooltipClient
{
public:
    explicit ScoreView (BardbarianProcessor& p);
    void setScore (const bard::Score& s);
    void setPlayhead (double quarters);
    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseMove (const juce::MouseEvent&) override;
    void mouseExit (const juce::MouseEvent&) override;

    static juce::Colour colourFor (int instrument);

private:
    int laneAt (juce::Point<int> p) const;
    juce::Rectangle<int> gridArea() const;

    BardbarianProcessor& proc;
    bard::Score score;
    double playhead = -1.0;
    bool dragging = false;
    int hoverLane = -2;
    static constexpr int kLabelW = 112;
};

/** A chip that starts an external drag of the full MIDI loop. */
class DragChip : public juce::Component, public juce::SettableTooltipClient
{
public:
    explicit DragChip (BardbarianProcessor& p);
    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseEnter (const juce::MouseEvent&) override { repaint(); }
    void mouseExit (const juce::MouseEvent&) override { repaint(); }

private:
    BardbarianProcessor& proc;
    bool dragging = false;
};
