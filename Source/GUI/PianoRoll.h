#pragma once
#include "../PluginProcessor.h"
#include "Themes.h"
#include "Widgets.h"

namespace arp
{
class PianoRoll : public juce::Component, private juce::ScrollBar::Listener
{
public:
    enum class Tool { Select, Draw, Paint, Erase };

    explicit PianoRoll (BardbarianProcessor&);
    ~PianoRoll() override;

    void setTool (Tool t) { tool = t; updateCursor(); }
    Tool getTool() const { return tool; }
    void setSnap (double beats) { snap = beats; repaint(); }
    double getSnap() const { return snap; }
    void zoomToFit();
    void zoomHorizontal (float factor);
    void refreshFromProcessor();      // call when the processor clip changes
    void tick();                      // playhead animation

    std::function<void (const juce::String&)> onHover;                 // info strip text
    std::function<void (int bar, int degree)> onChordLaneEdit;         // chord lane popup result
    std::function<void (int bar)> onBarSelect;                         // double-click on a bar number

    void paint (juce::Graphics&) override;
    void resized() override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override;
    void mouseMove (const juce::MouseEvent&) override;
    void mouseDoubleClick (const juce::MouseEvent&) override;
    void mouseWheelMove (const juce::MouseEvent&, const juce::MouseWheelDetails&) override;
    void mouseExit (const juce::MouseEvent&) override;
    bool keyPressed (const juce::KeyPress&) override;

    static constexpr int keyW = 58, rulerH = 18, chordH = 22, headerH = rulerH + chordH;
    static constexpr int laneH = 50, laneGap = 4, barH = 12;

private:
    BardbarianProcessor& proc;
    Tool tool = Tool::Select;
    double snap = 0.25;
    double ppb = 60.0;          // pixels per beat
    float rowH = 12.0f;
    double scrollBeat = 0.0;
    double topPitch = 84.0;
    juce::ScrollBar hbar { false }, vbar { true };
    LockButton velLock, gateLock;
    IconButton velDice { IconButton::SmallDice, "Randomize velocities (selected notes, or all)" },
               gateDice { IconButton::SmallDice, "Randomize gates (selected notes, or all)" };

    Clip work;                  // working copy during gestures
    bool gesture = false;
    enum class Drag { None, Move, Resize, Marquee, Create, Paint, Erase, KeyPreview, Scrub, LaneVel, LaneGate } drag = Drag::None;
    juce::Point<int> downPos;
    double downBeat = 0;
    int downPitch = 0;
    std::vector<Note> dragOrigin;
    juce::Rectangle<int> marquee;
    int previewNote = -1;
    double lastLength = 0.5;
    double lastPlayhead = -1;
    std::array<bool, 128> activeKeys {};
    int lastRecVersion = -1;
    bool wasRecording = false;

    // velocity / gate lanes
    juce::Point<int> laneLast;
    std::vector<int> laneSingle;     // notes edited by a single click (a stem / chord)
    bool lanePainting = false;
    juce::Rectangle<int> velLane() const;
    juce::Rectangle<int> gateLane() const;
    bool laneAffects (const Note&) const;
    float laneValueFromY (bool gate, int y) const;
    float laneYFromValue (bool gate, float v) const;
    std::vector<int> stemsNear (int x) const;
    void laneSet (bool gate, const std::vector<int>& idx, float value);
    void lanePaintSegment (bool gate, juce::Point<int> a, juce::Point<int> b);
    void paintLane (juce::Graphics&, bool gate);

    juce::Rectangle<int> gridArea() const;
    double xToBeat (int x) const { return scrollBeat + (x - keyW) / ppb; }
    float beatToX (double b) const { return (float) (keyW + (b - scrollBeat) * ppb); }
    int yToPitch (int y) const { return (int) std::floor (topPitch - (y - headerH) / rowH) ; }
    float pitchToY (int p) const { return headerH + (float) ((topPitch - p - 1) * rowH); }
    double snapBeat (double b) const { return snap > 0 ? std::floor (b / snap + 1.0e-6) * snap : b; }
    int noteAt (juce::Point<int>, bool& onRightEdge) const;
    void beginGesture();
    void endGesture();
    void pushWork();
    void updateScrollbars();
    void scrollBarMoved (juce::ScrollBar*, double) override;
    void updateCursor();
    void eraseAt (juce::Point<int>);
    void paintAt (juce::Point<int>);
    void previewOn (int pitch);
    void previewOff();
    const Theme& theme() const;
};
} // namespace arp
