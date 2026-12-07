#pragma once
#include <juce_gui_basics/juce_gui_basics.h>
#include <juce_audio_processors/juce_audio_processors.h>
#include "Themes.h"

namespace arp
{
/** Small padlock toggle. Locked settings are left alone by the dice. */
class LockButton : public juce::Button
{
public:
    LockButton() : juce::Button ("lock") { setClickingTogglesState (true); setTooltip ("Lock: protect this setting from the dice"); }
    void paintButton (juce::Graphics&, bool over, bool down) override;
};

/** Arrow-picture button (up / down / left / right). */
class ArrowButton : public juce::Button
{
public:
    enum Dir { Up, Down, Left, Right };
    ArrowButton (Dir d, const juce::String& tip) : juce::Button ("arrow"), dir (d) { setTooltip (tip); }
    void paintButton (juce::Graphics&, bool over, bool down) override;
private:
    Dir dir;
};

/** Undo / redo picture button: a curved arrow (undo points back to the left, redo is its mirror). */
class UndoRedoButton : public juce::Button
{
public:
    UndoRedoButton (bool isRedo, const juce::String& tip) : juce::Button (isRedo ? "redo" : "undo"), redo (isRedo) { setTooltip (tip); }
    void paintButton (juce::Graphics&, bool over, bool down) override;
private:
    bool redo;
};

/** Picture button with universal symbols (transport, tools, speaker, skull ...).
    Optionally bound to a bool parameter (e.g. Sound: speaker, crossed out when off). */
class IconButton : public juce::Button
{
public:
    enum Icon { Play, Stop, Record, Trash, Eraser, Brush, Pencil, Speaker, Skull, Square,
                FatUp, FatDown, Pointer, SmallDice, SelectAll, Cancel };
    IconButton (Icon i, const juce::String& tip, bool danger = false) : juce::Button ("icon"), icon (i), isDanger (danger) { setTooltip (tip); }
    void attach (juce::AudioProcessorValueTreeState&, const juce::String& paramId);
    void paintButton (juce::Graphics&, bool over, bool down) override;
    /** Draw just the symbol (also used for static icons next to combo boxes). */
    static void drawIcon (juce::Graphics&, Icon, juce::Rectangle<float>, juce::Colour fg, juce::Colour bg, bool on);
    bool plain = false;   // no button background (static label icon)
private:
    Icon icon;
    bool isDanger;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> att;
};

/** The big dice. */
class DiceButton : public juce::Button
{
public:
    DiceButton() : juce::Button ("dice") { setTooltip ("Randomize every unlocked setting and generate"); }
    void paintButton (juce::Graphics&, bool over, bool down) override;
    void clicked() override { face = 1 + juce::Random::getSystemRandom().nextInt (6); repaint(); }
private:
    int face = 5;
};

/** Knob + caption + optional lock, attached to an APVTS parameter. */
class LabeledKnob : public juce::Component
{
public:
    LabeledKnob (juce::AudioProcessorValueTreeState&, const juce::String& paramId, const juce::String& caption, bool withLock = false);
    void resized() override;
    void paint (juce::Graphics&) override;
    juce::Slider slider;
    LockButton lock;
    bool hasLock;
private:
    juce::String caption;
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> att;
};

/** Toggle bound to a bool parameter. */
class ParamToggle : public juce::TextButton
{
public:
    ParamToggle (juce::AudioProcessorValueTreeState&, const juce::String& paramId, const juce::String& text);
private:
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> att;
};

/** Component you can drag straight into a DAW / explorer to drop the clip as a .mid file. */
class MidiDragZone : public juce::Component, public juce::SettableTooltipClient
{
public:
    std::function<juce::StringArray()> makeFile;   // full paths (the melody, plus the bass file when there is one)
    void paint (juce::Graphics&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override { dragging = false; }
private:
    bool dragging = false;
};

/** Section heading painter. */
void drawSection (juce::Graphics&, juce::Rectangle<int> r, const juce::String& title, const Theme&);
} // namespace arp
