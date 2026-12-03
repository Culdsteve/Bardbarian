#include "ScoreView.h"

#include <cmath>

using namespace juce;

namespace
{
const Colour kGrid (0xff2c231c);
const Colour kBar (0xff4a3826);
const Colour kText (0xffeadbc2);
const Colour kTextDim (0xff9c8a70);
const Colour kBronze (0xffc8913f);
} // namespace

Colour ScoreView::colourFor (int i)
{
    static const uint32 c[] = { 0xffd69a3c, 0xfff2c14e, 0xffc0643a, 0xff9a4b2a, 0xffb8a27a, 0xff6f9a6a,
                                0xff8fc48a, 0xffc9a0dc, 0xff5fb2c4, 0xffb0b0b0, 0xff9fd6e6 };
    return Colour (c[jlimit (0, 10, i)]);
}

ScoreView::ScoreView (BardbarianProcessor& p) : proc (p)
{
    setTooltip ("Drag an instrument name to drop that part into your DAW; drag the roll to drop the full score");
}

void ScoreView::setScore (const bard::Score& s)
{
    score = s;
    repaint();
}

void ScoreView::setPlayhead (double q)
{
    if (std::abs (q - playhead) > 1e-4)
    {
        playhead = q;
        repaint();
    }
}

Rectangle<int> ScoreView::gridArea() const
{
    return getLocalBounds().reduced (6).withTrimmedLeft (kLabelW).withTrimmedTop (16);
}

int ScoreView::laneAt (Point<int> p) const
{
    const auto g = gridArea();
    if (score.tracks.empty() || p.y < g.getY() || p.y >= g.getBottom()) return -2;
    const float laneH = (float) g.getHeight() / (float) score.tracks.size();
    const int lane = (int) ((p.y - g.getY()) / laneH);
    if (lane < 0 || lane >= (int) score.tracks.size()) return -2;
    return p.x < g.getX() ? lane : -1;   // -1: the roll itself (all tracks)
}

void ScoreView::paint (Graphics& g)
{
    auto r = getLocalBounds().toFloat().reduced (1.0f);
    g.setColour (Colour (0xff1a1410));
    g.fillRoundedRectangle (r, 8.0f);
    g.setColour (kBar);
    g.drawRoundedRectangle (r, 8.0f, 1.2f);

    const auto grid = gridArea();
    if (score.empty())
    {
        g.setColour (kTextDim);
        g.drawText ("Press FORGE A LOOP", getLocalBounds(), Justification::centred);
        return;
    }
    const double total = std::max (1, score.lengthTicks);
    auto xOf = [&] (double tick) { return (float) grid.getX() + (float) (tick / total) * (float) grid.getWidth(); };

    // bar lines + metre labels
    g.setFont (FontOptions (10.0f));
    int bar = 0;
    for (size_t mi = 0; mi < score.meters.size(); ++mi)
    {
        const auto& m = score.meters[mi];
        const int end = mi + 1 < score.meters.size() ? score.meters[mi + 1].tick : score.lengthTicks;
        const int barLen = m.numerator * bard::kPPQ * 4 / m.denominator;
        for (int t = m.tick; t < end; t += barLen, ++bar)
        {
            const float x = xOf (t);
            const bool phrase = bar % 4 == 0;
            g.setColour (phrase ? kBar.brighter (0.3f) : kGrid);
            g.drawVerticalLine ((int) x, (float) grid.getY(), (float) grid.getBottom());
            const bool firstPhrase = bar < 4;
            if (phrase || firstPhrase)
            {
                g.setColour (kTextDim);
                const String metre = String (m.numerator) + "/" + String (m.denominator);
                g.drawText (phrase ? String (bar + 1) + (firstPhrase ? "  " + metre : String()) : (t == m.tick ? metre : String()),
                            Rectangle<float> (x + 2.0f, (float) grid.getY() - 15.0f, 80.0f, 14.0f), Justification::centredLeft);
            }
        }
    }

    const int nt = (int) score.tracks.size();
    const float laneH = (float) grid.getHeight() / (float) nt;
    for (int ti = 0; ti < nt; ++ti)
    {
        const auto& tr = score.tracks[(size_t) ti];
        const float y0 = (float) grid.getY() + laneH * (float) ti;
        const Colour col = colourFor (tr.instrument);

        // lane label (drag handle)
        auto label = Rectangle<float> (8.0f, y0 + 1.0f, (float) kLabelW - 10.0f, laneH - 2.0f);
        g.setColour (hoverLane == ti ? col.withAlpha (0.35f) : col.withAlpha (0.12f));
        g.fillRoundedRectangle (label, 4.0f);
        g.setColour (col);
        g.fillRoundedRectangle (label.withWidth (4.0f), 2.0f);
        g.setColour (kText);
        g.setFont (FontOptions (jlimit (9.0f, 13.0f, laneH * 0.55f), Font::bold));
        g.drawText (String (bard::instrumentShortName (tr.instrument)), label.withTrimmedLeft (9.0f), Justification::centredLeft);
        g.setColour (kTextDim);
        g.setFont (FontOptions (9.0f));
        g.drawText ("ch" + String (tr.instrument + 1), label.withTrimmedRight (4.0f), Justification::centredRight);

        g.setColour (kGrid);
        g.drawHorizontalLine ((int) (y0 + laneH), (float) grid.getX(), (float) grid.getRight());

        int lo = 127, hi = 0;
        for (const auto& n : tr.notes) { lo = std::min (lo, n.note); hi = std::max (hi, n.note); }
        const float span = (float) std::max (12, hi - lo + 1);
        for (const auto& n : tr.notes)
        {
            const float x = xOf (n.tick), w = std::max (1.5f, xOf (n.tick + n.length) - x);
            const float yy = y0 + 2.0f + (laneH - 5.0f) * (1.0f - (float) (n.note - lo + 1) / span);
            g.setColour (col.withAlpha (0.35f + 0.65f * (float) n.velocity / 127.0f));
            g.fillRect (x, yy, w, std::max (1.5f, (laneH - 4.0f) / span * 1.6f));
        }
    }

    if (playhead >= 0.0)
    {
        const float x = xOf (playhead * bard::kPPQ);
        g.setColour (kBronze);
        g.drawLine (x, (float) grid.getY() - 4.0f, x, (float) grid.getBottom(), 2.0f);
    }
}

void ScoreView::mouseDown (const MouseEvent&) { dragging = false; }

void ScoreView::mouseDrag (const MouseEvent& e)
{
    if (dragging || e.getDistanceFromDragStart() < 6) return;
    const int lane = laneAt (e.getMouseDownPosition());
    if (lane == -2) return;
    dragging = true;
    const File f = proc.writeTempMidi (lane);
    if (f.existsAsFile())
        DragAndDropContainer::performExternalDragDropOfFiles ({ f.getFullPathName() }, false, this);
}

void ScoreView::mouseMove (const MouseEvent& e)
{
    const int l = laneAt (e.getPosition());
    const int lane = l >= 0 ? l : -2;
    setMouseCursor (l != -2 ? MouseCursor::DraggingHandCursor : MouseCursor::NormalCursor);
    if (lane != hoverLane) { hoverLane = lane; repaint(); }
}

void ScoreView::mouseExit (const MouseEvent&)
{
    if (hoverLane != -2) { hoverLane = -2; repaint(); }
}

// ---------------------------------------------------------------------------
DragChip::DragChip (BardbarianProcessor& p) : proc (p)
{
    setMouseCursor (MouseCursor::DraggingHandCursor);
    setTooltip ("Drag this into your DAW's arrangement: a multitrack MIDI file of the loop (one track per instrument)");
}

void DragChip::paint (Graphics& g)
{
    auto r = getLocalBounds().toFloat().reduced (1.0f);
    const bool over = isMouseOver();
    g.setColour (over ? kBronze : kBronze.withAlpha (0.18f));
    g.fillRoundedRectangle (r, 6.0f);
    g.setColour (kBronze);
    g.drawRoundedRectangle (r, 6.0f, 1.5f);
    // little MIDI-file glyph
    auto icon = r.removeFromLeft (r.getHeight()).reduced (7.0f);
    g.setColour (over ? Colour (0xff15110e) : kText);
    g.drawRoundedRectangle (icon, 2.0f, 1.4f);
    for (int i = 0; i < 3; ++i)
        g.fillRect (icon.getX() + 3.0f + i * (icon.getWidth() - 6.0f) / 3.0f, icon.getCentreY() - 1.0f, 3.0f, 2.0f + (float) i * 2.0f);
    g.setFont (FontOptions (13.0f, Font::bold));
    g.drawText ("DRAG MIDI  >  DAW", r, Justification::centred);
}

void DragChip::mouseDown (const MouseEvent&) { dragging = false; }

void DragChip::mouseDrag (const MouseEvent& e)
{
    if (dragging || e.getDistanceFromDragStart() < 4) return;
    dragging = true;
    const File f = proc.writeTempMidi (-1);
    if (f.existsAsFile())
        DragAndDropContainer::performExternalDragDropOfFiles ({ f.getFullPathName() }, false, this);
}
