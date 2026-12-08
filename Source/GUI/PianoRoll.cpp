#include "PianoRoll.h"

namespace arp
{
PianoRoll::PianoRoll (BardbarianProcessor& p) : proc (p)
{
    setWantsKeyboardFocus (true);
    addAndMakeVisible (hbar);
    addAndMakeVisible (vbar);
    hbar.addListener (this);
    vbar.addListener (this);
    hbar.setAutoHide (false);
    vbar.setAutoHide (false);
    for (auto* c : std::initializer_list<juce::Component*> { &velLock, &gateLock, &velDice, &gateDice })
        addAndMakeVisible (c);
    velLock.setTooltip ("Lock velocities: the dice leaves them alone");
    gateLock.setTooltip ("Lock gates: the dice leaves them alone");
    velLock.onClick = [this] { proc.setLocked ("vel", velLock.getToggleState()); };
    gateLock.onClick = [this] { proc.setLocked ("gate", gateLock.getToggleState()); };
    velDice.onClick = [this] { proc.randomizeVelocities(); };
    gateDice.onClick = [this] { proc.randomizeGates(); };
    work = proc.getClip();
    updateCursor();
}

PianoRoll::~PianoRoll()
{
    previewOff();
}

const Theme& PianoRoll::theme() const
{
    if (auto* lf = dynamic_cast<FantasyLookAndFeel*> (&getLookAndFeel())) return lf->theme();
    return Themes::all().front();
}

juce::Rectangle<int> PianoRoll::gridArea() const
{
    return getLocalBounds().withTrimmedLeft (keyW).withTrimmedTop (headerH).withTrimmedRight (12)
                           .withTrimmedBottom (barH + 2 * (laneH + laneGap));
}

juce::Rectangle<int> PianoRoll::velLane() const
{
    auto ga = gridArea();
    return { ga.getX(), ga.getBottom() + laneGap, ga.getWidth(), laneH };
}

juce::Rectangle<int> PianoRoll::gateLane() const
{
    auto v = velLane();
    return v.translated (0, laneH + laneGap);
}

void PianoRoll::refreshFromProcessor()
{
    if (! gesture) work = proc.getClip();
    velLock.setToggleState (proc.isLocked ("vel"), juce::dontSendNotification);
    gateLock.setToggleState (proc.isLocked ("gate"), juce::dontSendNotification);
    updateScrollbars();
    repaint();
}

void PianoRoll::zoomToFit()
{
    const auto& c = proc.getClip();
    auto ga = gridArea();
    if (ga.getWidth() <= 0) return;
    ppb = juce::jlimit (6.0, 400.0, ga.getWidth() / juce::jmax (1.0, c.lengthBeats));
    scrollBeat = 0;
    int lo = 127, hi = 0;
    for (auto& n : c.notes) { lo = juce::jmin (lo, n.pitch); hi = juce::jmax (hi, n.pitch); }
    for (auto& n : c.bass)  { lo = juce::jmin (lo, n.pitch); hi = juce::jmax (hi, n.pitch); }
    if (c.notes.empty()) { lo = c.rootMidi() - 12; hi = c.rootMidi() + 12; }
    const int span = juce::jmax (24, hi - lo + 6);
    rowH = juce::jlimit (5.0f, 22.0f, (float) ga.getHeight() / (float) span);
    const double visible = ga.getHeight() / rowH;
    topPitch = juce::jlimit (visible, 128.0, (double) (hi + lo) / 2.0 + visible / 2.0 + 1.0);
    updateScrollbars();
    repaint();
}

void PianoRoll::zoomHorizontal (float f)
{
    ppb = juce::jlimit (6.0, 600.0, ppb * f);
    updateScrollbars();
    repaint();
}

void PianoRoll::updateScrollbars()
{
    auto ga = gridArea();
    const double len = juce::jmax (1.0, proc.getClip().lengthBeats);
    const double visBeats = ga.getWidth() / ppb;
    hbar.setRangeLimits (0.0, juce::jmax (len, visBeats));
    hbar.setCurrentRange (scrollBeat, visBeats, juce::dontSendNotification);
    const double visRows = ga.getHeight() / rowH;
    vbar.setRangeLimits (0.0, 128.0);
    vbar.setCurrentRange (128.0 - topPitch, visRows, juce::dontSendNotification);
}

void PianoRoll::scrollBarMoved (juce::ScrollBar* b, double start)
{
    if (b == &hbar) scrollBeat = start;
    else topPitch = 128.0 - start;
    repaint();
}

void PianoRoll::resized()
{
    auto r = getLocalBounds();
    hbar.setBounds (r.removeFromBottom (barH).withTrimmedLeft (keyW).withTrimmedRight (12));
    vbar.setBounds (r.removeFromRight (12).withTrimmedTop (headerH).withTrimmedBottom (2 * (laneH + laneGap)));
    for (int i = 0; i < 2; ++i)
    {
        auto a = i == 0 ? velLane() : gateLane();
        auto row = juce::Rectangle<int> (2, a.getY() + 30, keyW - 4, 19);
        (i == 0 ? velLock : gateLock).setBounds (row.removeFromLeft (24));
        (i == 0 ? velDice : gateDice).setBounds (row.removeFromLeft (26).reduced (1, 0));
    }
    updateScrollbars();
}

void PianoRoll::updateCursor()
{
    switch (tool)
    {
        case Tool::Draw:  setMouseCursor (juce::MouseCursor::CrosshairCursor); break;
        case Tool::Paint: setMouseCursor (juce::MouseCursor::PointingHandCursor); break;
        case Tool::Erase: setMouseCursor (juce::MouseCursor::UpDownLeftRightResizeCursor); break;
        default:          setMouseCursor (juce::MouseCursor::NormalCursor); break;
    }
}

void PianoRoll::tick()
{
    const double ph = proc.getPlayheadBeat();
    auto act = proc.getActiveOutNotes();
    const bool rec = proc.recording.load();
    if (std::abs (ph - lastPlayhead) > 1.0e-4 || act != activeKeys
        || proc.getRecordPreviewVersion() != lastRecVersion || rec != wasRecording)
    {
        lastRecVersion = proc.getRecordPreviewVersion();
        wasRecording = rec;
        lastPlayhead = ph;
        activeKeys = act;
        repaint();
    }
}

void PianoRoll::paint (juce::Graphics& g)
{
    const auto& t = theme();
    const auto& c = work;
    auto ga = gridArea();
    g.fillAll (t.bg.darker (0.15f));

    // ---------------- rows
    {
        juce::Graphics::ScopedSaveState ss (g);
        g.reduceClipRegion (ga);
        const int pHi = (int) std::ceil (topPitch);
        const int pLo = juce::jmax (0, (int) std::floor (topPitch - ga.getHeight() / rowH) - 1);
        for (int p = pLo; p <= juce::jmin (127, pHi); ++p)
        {
            const float y = pitchToY (p);
            const bool inScale = Theory::isInScale (p, c.key, c.scale());
            const bool isRoot = ((p - c.key) % 12 + 12) % 12 == 0;
            if (isRoot) g.setColour (t.accent.withAlpha (0.13f));
            else if (inScale) g.setColour (t.panel.withAlpha (0.65f));
            else g.setColour (t.rowBlack);
            g.fillRect ((float) ga.getX(), y, (float) ga.getWidth(), rowH);
            if (p % 12 == 0)
            {
                g.setColour (t.gridBeat);
                g.drawHorizontalLine ((int) (y + rowH), (float) ga.getX(), (float) ga.getRight());
            }
        }

        // ---------------- vertical grid
        const double startB = std::floor (scrollBeat / snap) * snap;
        const double endB = xToBeat (ga.getRight());
        const double bpb = c.beatsPerBar();
        for (double b = startB; b <= endB; b += snap)
        {
            const float x = beatToX (b);
            const bool bar = std::fmod (b + 1.0e-6, bpb) < 2.0e-6;
            const bool beat = std::fmod (b + 1.0e-6, 1.0) < 2.0e-6;
            if (! bar && ! beat && snap * ppb < 5) continue;
            g.setColour (bar ? t.gridBar : beat ? t.gridBeat : t.gridStep);
            g.drawVerticalLine ((int) x, (float) ga.getY(), (float) ga.getBottom());
        }
        if (c.sig.isPair())
        {
            // the bar line inside an alternating pair (12/8 | 10/8): as strong as a bar line, dashed
            const double first = Theory::firstBarBeats (c.sig);
            g.setColour (t.gridBar.withMultipliedAlpha (0.8f));
            for (double b = std::floor (scrollBeat / bpb) * bpb + first; b <= endB; b += bpb)
            {
                const float x = beatToX (b);
                for (float y = (float) ga.getY(); y < (float) ga.getBottom(); y += 8.0f)
                    g.drawVerticalLine ((int) x, y, juce::jmin ((float) ga.getBottom(), y + 4.0f));
            }
        }
        // beyond clip end
        const float endX = beatToX (c.lengthBeats);
        if (endX < ga.getRight())
        {
            g.setColour (juce::Colours::black.withAlpha (0.35f));
            g.fillRect (juce::Rectangle<float> (endX, (float) ga.getY(), ga.getRight() - endX, (float) ga.getHeight()));
            g.setColour (t.accent2);
            g.drawVerticalLine ((int) endX, (float) ga.getY(), (float) ga.getBottom());
        }

        // ---------------- bass track (display only, its own colour)
        if (! c.bass.empty())
        {
            const auto bc = Themes::bassColour (t);
            for (auto& n : c.bass)
            {
                juce::Rectangle<float> r (beatToX (n.start), pitchToY (n.pitch), (float) (n.length * ppb), rowH);
                if (! r.intersects (ga.toFloat())) continue;
                const auto base = bc.withMultipliedBrightness (0.7f + 0.4f * n.velocity);
                g.setColour (base.withAlpha (0.9f));
                g.fillRoundedRectangle (r.reduced (0.5f, 0.5f), 2.5f);
                g.setColour (base.darker (0.7f));
                g.drawRoundedRectangle (r.reduced (0.5f, 0.5f), 2.5f, 0.8f);
                if (rowH >= 6.0f && r.getWidth() > 8.0f)
                {
                    const float fs = juce::jlimit (6.0f, 11.0f, rowH - 1.0f);
                    g.setColour (t.bg.withAlpha (0.9f));
                    g.setFont (juce::Font (juce::FontOptions (fs, juce::Font::bold)));
                    g.drawText (r.getWidth() > fs * 2.6f ? Theory::noteName (n.pitch) : Theory::keyNames()[n.pitch % 12],
                                r.reduced (2, 0), juce::Justification::centredLeft, false);
                }
            }
            g.setColour (bc);
            g.setFont (juce::Font (juce::FontOptions (11.0f, juce::Font::bold)));
            g.drawText ("BASS", ga.reduced (8, 4).removeFromBottom (14), juce::Justification::bottomLeft);
        }

        // ---------------- drum strip (display only): one lane per drum used, along the bottom
        if (! c.drums.empty())
        {
            static const std::pair<int, const char*> lanesAll[] = {
                { 49, "Cymbal" }, { 52, "Tam-tam" }, { 56, "Anvil hi" }, { 54, "Anvil lo" }, { 40, "Snare acc" }, { 38, "Snare" },
                { 48, "Tom hi" }, { 45, "Tom mid" }, { 43, "Tom lo-mid" }, { 47, "Tenor drum" }, { 41, "Tom lo" }, { 36, "Gran cassa" } };
            std::vector<std::pair<int, const char*>> lanes;
            for (auto& l : lanesAll)
                for (auto& n : c.drums) if (n.pitch == l.first) { lanes.push_back (l); break; }
            if (! lanes.empty())
            {
                const auto dc = Themes::drumsColour (t);
                const float laneH = juce::jlimit (5.0f, 11.0f, (float) ga.getHeight() * 0.3f / (float) lanes.size());
                auto strip = ga.toFloat().removeFromBottom (laneH * (float) lanes.size() + 4.0f);
                g.setColour (t.bg.withAlpha (0.78f));
                g.fillRect (strip);
                g.setColour (dc.withAlpha (0.55f));
                g.drawHorizontalLine ((int) strip.getY(), strip.getX(), strip.getRight());
                for (size_t li = 0; li < lanes.size(); ++li)
                {
                    const float y = strip.getY() + 2.0f + laneH * (float) li;
                    if (laneH >= 8.0f)
                    {
                        g.setColour (dc.withAlpha (0.45f));
                        g.setFont (juce::Font (juce::FontOptions (laneH - 1.0f)));
                        g.drawText (lanes[li].second, juce::Rectangle<float> (strip.getRight() - 80.0f, y, 74.0f, laneH), juce::Justification::centredRight);
                    }
                    for (auto& n : c.drums)
                    {
                        if (n.pitch != lanes[li].first) continue;
                        const float x = beatToX (n.start);
                        if (x < strip.getX() - 4 || x > strip.getRight()) continue;
                        const float w = juce::jmax (3.0f, juce::jmin ((float) (n.length * ppb), laneH * 0.9f));
                        g.setColour (dc.withMultipliedBrightness (0.55f + 0.5f * n.velocity));
                        g.fillRoundedRectangle (juce::Rectangle<float> (x, y + 0.5f, w, laneH - 1.0f), 1.5f);
                    }
                }
                g.setColour (dc);
                g.setFont (juce::Font (juce::FontOptions (11.0f, juce::Font::bold)));
                g.drawText ("DRUMS", strip.reduced (8, 0).withHeight (14).translated (0, -15), juce::Justification::bottomLeft);
            }
        }

        // ---------------- notes
        for (auto& n : c.notes)
        {
            juce::Rectangle<float> r (beatToX (n.start), pitchToY (n.pitch), (float) (n.length * ppb), rowH);
            if (! r.intersects (ga.toFloat())) continue;
            auto base = n.selected ? t.noteSel : t.note;
            base = base.withMultipliedBrightness (0.65f + 0.45f * n.velocity);
            g.setColour (base);
            g.fillRoundedRectangle (r.reduced (0.5f, 0.5f), 2.5f);
            g.setColour (n.selected ? juce::Colours::white : base.darker (0.6f));
            g.drawRoundedRectangle (r.reduced (0.5f, 0.5f), 2.5f, n.selected ? 1.4f : 0.8f);
            // velocity bar
            g.setColour (juce::Colours::white.withAlpha (0.35f));
            g.fillRect (r.getX() + 2, r.getBottom() - 2.5f, juce::jmax (0.0f, (r.getWidth() - 4) * n.velocity), 1.5f);
            // letter label: name + octave when there is room, otherwise just the letter
            if (rowH >= 6.0f && r.getWidth() > 8.0f)
            {
                const float fs = juce::jlimit (6.0f, 11.0f, rowH - 1.0f);
                g.setColour (t.bg.withAlpha (0.9f));
                g.setFont (juce::Font (juce::FontOptions (fs, juce::Font::bold)));
                const auto letter = Theory::keyNames()[n.pitch % 12];
                const bool full = r.getWidth() > fs * 2.6f;
                g.drawText (full ? Theory::noteName (n.pitch) : letter, r.reduced (2, 0), juce::Justification::centredLeft, false);
            }
        }

        // ---------------- notes being recorded right now (ghosts that grow while held)
        if (proc.recording.load())
        {
            for (auto& n : proc.getRecordPreview())
            {
                juce::Rectangle<float> r (beatToX (n.start), pitchToY (n.pitch), (float) juce::jmax (3.0, n.length * ppb), rowH);
                if (! r.intersects (ga.toFloat())) continue;
                g.setColour (t.danger.withAlpha (0.25f + 0.35f * n.velocity));
                g.fillRoundedRectangle (r.reduced (0.5f, 0.5f), 2.5f);
                g.setColour (t.danger.brighter (0.4f));
                g.drawRoundedRectangle (r.reduced (0.5f, 0.5f), 2.5f, 1.2f);
            }
            g.setColour (t.danger);
            g.setFont (juce::Font (juce::FontOptions (12.0f, juce::Font::bold)));
            g.drawText (juce::String ("REC") + (proc.recLoop ? "  LOOP" : "") + (proc.recOverdub ? "  OVERDUB" : "")
                            + "  " + juce::String ((int) proc.getRecordPreview().size()) + " notes",
                        ga.reduced (8, 4), juce::Justification::topRight);
        }

        // ---------------- bar select: dim the other bars, outline the selected one
        if (proc.getSelectedBar() >= 0)
        {
            double b0, b1;
            Transforms::barRange (c, proc.getSelectedBar(), b0, b1);
            const float x0 = beatToX (b0), x1 = beatToX (b1);
            const auto gf = ga.toFloat();
            g.setColour (juce::Colours::black.withAlpha (0.62f));
            if (x0 > gf.getX()) g.fillRect (juce::Rectangle<float> (gf.getX(), gf.getY(), x0 - gf.getX(), gf.getHeight()));
            if (x1 < gf.getRight()) g.fillRect (juce::Rectangle<float> (x1, gf.getY(), gf.getRight() - x1, gf.getHeight()));
            g.setColour (t.accent.withAlpha (0.07f));
            g.fillRect (juce::Rectangle<float> (x0, gf.getY(), x1 - x0, gf.getHeight()));
            g.setColour (t.accent);
            g.drawRect (juce::Rectangle<float> (x0, gf.getY(), x1 - x0, gf.getHeight()), 2.0f);
            g.setFont (juce::Font (juce::FontOptions (12.0f, juce::Font::bold)));
            g.drawText ("BAR " + juce::String (proc.getSelectedBar() + 1) + " SELECTED",
                        juce::Rectangle<float> (x0 + 6, gf.getY() + 4, juce::jmax (120.0f, x1 - x0 - 12), 16), juce::Justification::topLeft);
        }

        // ---------------- playhead
        const double ph = proc.getPlayheadBeat();
        if (ph > 0.0 || proc.playing.load())
        {
            const float x = beatToX (ph);
            g.setColour (t.playhead.withAlpha (0.25f));
            g.fillRect (x - 3, (float) ga.getY(), 6.0f, (float) ga.getHeight());
            g.setColour (t.playhead);
            g.drawVerticalLine ((int) x, (float) ga.getY(), (float) ga.getBottom());
        }

        if (drag == Drag::Marquee)
        {
            g.setColour (t.accent2.withAlpha (0.15f));
            g.fillRect (marquee);
            g.setColour (t.accent2);
            g.drawRect (marquee, 1);
        }
    }

    // ---------------- ruler + chord lane
    auto ruler = juce::Rectangle<int> (keyW, 0, getWidth() - keyW - 12, rulerH);
    auto lane = juce::Rectangle<int> (keyW, rulerH, getWidth() - keyW - 12, chordH);
    g.setColour (t.panel);
    g.fillRect (ruler);
    g.setColour (t.panel2);
    g.fillRect (lane);
    {
        juce::Graphics::ScopedSaveState ss (g);
        g.reduceClipRegion (ruler.getUnion (lane));
        const double bpb = c.beatsPerBar();
        const int firstBar = (int) std::floor (scrollBeat / bpb);
        const int lastBar = (int) std::ceil (xToBeat (ga.getRight()) / bpb);
        g.setFont (juce::Font (juce::FontOptions (12.0f, juce::Font::bold)));
        for (int bar = juce::jmax (0, firstBar); bar <= lastBar; ++bar)
        {
            const float x0 = beatToX (bar * bpb), x1 = beatToX ((bar + 1) * bpb);
            g.setColour (t.textDim);
            g.drawText (juce::String (bar + 1), juce::Rectangle<float> (x0 + 3, 0, 40, (float) rulerH), juce::Justification::centredLeft);
            if (c.sig.isPair())
            {
                const float xm = beatToX (bar * bpb + Theory::firstBarBeats (c.sig));
                g.setFont (juce::Font (juce::FontOptions (10.0f)));
                g.drawText (juce::String (c.sig.num) + "/" + juce::String (c.sig.den), juce::Rectangle<float> (x0 + 22, 0, 40, (float) rulerH), juce::Justification::centredLeft);
                g.drawText (juce::String (c.sig.num2) + "/" + juce::String (c.sig.den), juce::Rectangle<float> (xm + 3, 0, 40, (float) rulerH), juce::Justification::centredLeft);
                g.setFont (juce::Font (juce::FontOptions (12.0f, juce::Font::bold)));
            }
            g.setColour (t.outline);
            g.drawVerticalLine ((int) x0, 0, (float) headerH);
            if (bar * bpb < c.lengthBeats)
            {
                const int deg = c.degreeAtBeat (bar * bpb + 0.001);
                auto cell = juce::Rectangle<float> (x0 + 2, (float) rulerH + 2, x1 - x0 - 4, (float) chordH - 4);
                g.setColour (t.accent.withAlpha (0.28f));
                g.fillRoundedRectangle (cell, 4.0f);
                g.setColour (t.text);
                g.drawText (Theory::diatonicChordName (c.key, c.scale(), deg), cell, juce::Justification::centred);
            }
        }
        // playhead in ruler
        const float x = beatToX (proc.getPlayheadBeat());
        g.setColour (t.playhead);
        juce::Path tri;
        tri.addTriangle (x - 5, 0, x + 5, 0, x, 8);
        g.fillPath (tri);
    }

    // ---------------- keyboard
    auto kb = juce::Rectangle<int> (0, headerH, keyW, ga.getHeight());
    {
        juce::Graphics::ScopedSaveState ss (g);
        g.reduceClipRegion (kb);
        const int pHi = (int) std::ceil (topPitch);
        const int pLo = juce::jmax (0, (int) std::floor (topPitch - ga.getHeight() / rowH) - 1);
        for (int p = pLo; p <= juce::jmin (127, pHi); ++p)
        {
            const float y = pitchToY (p);
            const int pc = p % 12;
            const bool black = pc == 1 || pc == 3 || pc == 6 || pc == 8 || pc == 10;
            auto keyR = juce::Rectangle<float> (0, y, (float) keyW, rowH);
            g.setColour (activeKeys[(size_t) p] ? t.accent : (black ? juce::Colour (0xff1b1b22) : juce::Colour (0xffe9e6f0)));
            g.fillRect (black ? keyR.withWidth (keyW * 0.62f) : keyR);
            if (black)
            {
                g.setColour (juce::Colour (0xffe9e6f0));
                g.fillRect (keyR.withTrimmedLeft (keyW * 0.62f));
            }
            g.setColour (juce::Colours::black.withAlpha (0.25f));
            g.drawHorizontalLine ((int) (y + rowH), 0, (float) keyW);
            if (pc == 0 && rowH >= 7)
            {
                g.setColour (juce::Colours::black);
                g.setFont (juce::Font (juce::FontOptions (juce::jmin (11.0f, rowH))));
                g.drawText (Theory::noteName (p), keyR.withTrimmedRight (3), juce::Justification::centredRight);
            }
        }
    }
    paintLane (g, false);
    paintLane (g, true);

    g.setColour (t.panel);
    g.fillRect (0, 0, keyW, headerH);
    g.setColour (t.textDim);
    g.setFont (juce::Font (juce::FontOptions (10.5f, juce::Font::bold)));
    g.drawText ("BAR", juce::Rectangle<int> (0, 0, keyW, rulerH), juce::Justification::centred);
    g.drawText ("CHORD", juce::Rectangle<int> (0, rulerH, keyW, chordH), juce::Justification::centred);
    g.setColour (t.outline);
    g.drawRect (getLocalBounds(), 1);
}

// ============================================================================ interaction
int PianoRoll::noteAt (juce::Point<int> pt, bool& edge) const
{
    edge = false;
    for (int i = (int) work.notes.size() - 1; i >= 0; --i)
    {
        const auto& n = work.notes[(size_t) i];
        juce::Rectangle<float> r (beatToX (n.start), pitchToY (n.pitch), (float) (n.length * ppb), rowH);
        if (r.contains (pt.toFloat()))
        {
            edge = pt.x > r.getRight() - juce::jmin (8.0f, r.getWidth() * 0.35f);
            return i;
        }
    }
    return -1;
}

void PianoRoll::beginGesture()
{
    gesture = true;
    work = proc.getClip();
    proc.beginEditGesture();
}

void PianoRoll::pushWork()
{
    proc.updateClipNoUndo (work);
}

void PianoRoll::endGesture()
{
    if (! gesture) return;
    gesture = false;
    work.clampToLength();
    proc.commitClip (work, true);
    work = proc.getClip();
}

void PianoRoll::previewOn (int pitch)
{
    if (pitch == previewNote) return;
    previewOff();
    if (pitch < 0 || pitch > 127) return;
    previewNote = pitch;
    proc.previewNote (pitch, true);    // straight to the instrument, not through the arp
}

void PianoRoll::previewOff()
{
    if (previewNote >= 0) proc.previewNote (previewNote, false);
    previewNote = -1;
}

// ============================================================================ velocity / gate lanes
bool PianoRoll::laneAffects (const Note& n) const
{
    return ! work.anySelected() || n.selected;
}

float PianoRoll::laneValueFromY (bool gate, int y) const
{
    auto a = gate ? gateLane() : velLane();
    const float f = juce::jlimit (0.0f, 1.0f, (float) (a.getBottom() - 2 - y) / (float) (a.getHeight() - 6));
    return gate ? juce::jlimit (0.05f, 2.0f, f * 2.0f) : juce::jlimit (1.0f / 127.0f, 1.0f, f);
}

float PianoRoll::laneYFromValue (bool gate, float v) const
{
    auto a = gate ? gateLane() : velLane();
    const float f = gate ? v / 2.0f : v;
    return (float) (a.getBottom() - 2) - f * (float) (a.getHeight() - 6);
}

std::vector<int> PianoRoll::stemsNear (int x) const
{
    // nearest stem within 6 px, plus every other note starting at the same time (a chord)
    int best = -1;
    float bestD = 6.5f;
    for (int i = 0; i < (int) work.notes.size(); ++i)
    {
        const auto& n = work.notes[(size_t) i];
        if (! laneAffects (n)) continue;
        const float d = std::abs (beatToX (n.start) + 2.0f - (float) x);
        if (d < bestD) { bestD = d; best = i; }
    }
    std::vector<int> out;
    if (best < 0) return out;
    const double st = work.notes[(size_t) best].start;
    for (int i = 0; i < (int) work.notes.size(); ++i)
        if (std::abs (work.notes[(size_t) i].start - st) < 1.0e-6 && laneAffects (work.notes[(size_t) i])) out.push_back (i);
    return out;
}

void PianoRoll::laneSet (bool gate, const std::vector<int>& idx, float value)
{
    for (auto i : idx)
    {
        if (i < 0 || i >= (int) work.notes.size()) continue;
        if (gate) work.notes[(size_t) i].gate = value;
        else work.notes[(size_t) i].velocity = value;
    }
}

void PianoRoll::lanePaintSegment (bool gate, juce::Point<int> a, juce::Point<int> b)
{
    if (a.x > b.x) std::swap (a, b);
    const float x0 = (float) a.x - 2.0f, x1 = (float) b.x + 2.0f;
    for (auto& n : work.notes)
    {
        if (! laneAffects (n)) continue;
        const float x = beatToX (n.start) + 2.0f;
        if (x < x0 || x > x1) continue;
        const float t = b.x == a.x ? 1.0f : juce::jlimit (0.0f, 1.0f, (x - (float) a.x) / (float) (b.x - a.x));
        const int y = (int) std::round (a.y + t * (b.y - a.y));
        const float v = laneValueFromY (gate, y);
        if (gate) n.gate = v; else n.velocity = v;
    }
}

void PianoRoll::paintLane (juce::Graphics& g, bool gate)
{
    const auto& t = theme();
    auto a = gate ? gateLane() : velLane();
    g.setColour (t.panel2.darker (0.25f));
    g.fillRect (a);
    g.setColour (t.panel);
    g.fillRect (juce::Rectangle<int> (0, a.getY(), keyW, a.getHeight()));
    g.setColour (t.textDim);
    g.setFont (juce::Font (juce::FontOptions (10.5f, juce::Font::bold)));
    g.drawText (gate ? "GATE" : "VEL", juce::Rectangle<int> (0, a.getY() + 4, keyW, 14), juce::Justification::centred);
    g.setFont (juce::Font (juce::FontOptions (9.5f)));
    g.drawText (gate ? "5-200%" : "1-127", juce::Rectangle<int> (0, a.getY() + 18, keyW, 12), juce::Justification::centred);

    juce::Graphics::ScopedSaveState ss (g);
    g.reduceClipRegion (a);
    // guide lines
    g.setColour (t.gridBeat);
    if (gate)
    {
        g.drawHorizontalLine ((int) laneYFromValue (true, 1.0f), (float) a.getX(), (float) a.getRight());
        g.setColour (t.textDim.withAlpha (0.6f));
        g.setFont (juce::Font (juce::FontOptions (9.0f)));
        g.drawText ("100%", a.withHeight (12).withY ((int) laneYFromValue (true, 1.0f) - 12).reduced (4, 0), juce::Justification::centredRight);
    }
    else
        for (float v : { 0.25f, 0.5f, 0.75f })
            g.drawHorizontalLine ((int) laneYFromValue (false, v), (float) a.getX(), (float) a.getRight());

    // bar lines
    const double bpb = work.beatsPerBar();
    for (double b = std::floor (scrollBeat / bpb) * bpb; b <= xToBeat (a.getRight()); b += bpb)
    {
        g.setColour (t.gridBar.withAlpha (0.6f));
        g.drawVerticalLine ((int) beatToX (b), (float) a.getY(), (float) a.getBottom());
    }

    const bool anySel = work.anySelected();
    for (auto& n : work.notes)
    {
        const float x = beatToX (n.start) + 2.0f;
        if (x < a.getX() - 4 || x > a.getRight() + 4) continue;
        const float v = gate ? n.gate : n.velocity;
        const float y = laneYFromValue (gate, v);
        const bool dim = anySel && ! n.selected;
        auto col = (n.selected ? t.noteSel : t.note).withAlpha (dim ? 0.35f : 1.0f);
        if (gate)
        {
            // gate also drawn as a bar showing how much of the note length sounds
            const float w = (float) juce::jmax (2.0, n.length * ppb * juce::jmin (1.0f, n.gate) - 1.0);
            g.setColour (col.withAlpha (dim ? 0.12f : 0.25f));
            g.fillRect (juce::Rectangle<float> (x - 2.0f, y, w, (float) a.getBottom() - y));
        }
        g.setColour (col);
        g.fillRect (juce::Rectangle<float> (x - 1.0f, y, 2.0f, (float) a.getBottom() - y));
        g.fillEllipse (x - 3.5f, y - 3.5f, 7.0f, 7.0f);
    }
}

void PianoRoll::eraseAt (juce::Point<int> pt)
{
    bool edge;
    const int i = noteAt (pt, edge);
    if (i >= 0)
    {
        work.notes.erase (work.notes.begin() + i);
        pushWork();
        repaint();
    }
}

void PianoRoll::paintAt (juce::Point<int> pt)
{
    const double b = snapBeat (xToBeat (pt.x));
    const int p = yToPitch (pt.y);
    if (b < 0 || b >= work.lengthBeats || p < 0 || p > 127) return;
    for (auto& n : work.notes)
        if (n.pitch == p && b >= n.start - 1.0e-6 && b < n.end() - 1.0e-6) return;
    Note n;
    n.pitch = p;
    n.start = b;
    n.length = snap > 0 ? snap : 0.25;
    n.velocity = 0.8f;
    work.notes.push_back (n);
    pushWork();
    repaint();
}

void PianoRoll::mouseDown (const juce::MouseEvent& e)
{
    grabKeyboardFocus();
    downPos = e.getPosition();
    downBeat = xToBeat (downPos.x);
    downPitch = yToPitch (downPos.y);

    // ruler: click / drag moves the playhead
    if (downPos.y < rulerH && downPos.x > keyW)
    {
        drag = Drag::Scrub;
        proc.seek (juce::jmax (0.0, downBeat));
        repaint();
        return;
    }

    // velocity / gate lanes
    const bool inVel = velLane().contains (downPos), inGate = gateLane().contains (downPos);
    if (inVel || inGate)
    {
        beginGesture();
        drag = inGate ? Drag::LaneGate : Drag::LaneVel;
        laneLast = downPos;
        laneSingle = stemsNear (downPos.x);
        lanePainting = laneSingle.empty();
        if (lanePainting) lanePaintSegment (inGate, downPos, downPos);
        else laneSet (inGate, laneSingle, laneValueFromY (inGate, downPos.y));
        pushWork();
        repaint();
        return;
    }
    if (downPos.y > gridArea().getBottom()) return;

    // chord lane
    if (downPos.y >= rulerH && downPos.y < headerH && downPos.x > keyW)
    {
        const auto& c = proc.getClip();
        const int bar = (int) std::floor (downBeat / c.beatsPerBar());
        if (bar < 0 || bar >= c.numBars()) return;
        juce::PopupMenu m;
        m.addSectionHeader ("Chord for bar " + juce::String (bar + 1));
        const int degs = (int) c.scale().steps.size();
        for (int d = 0; d < juce::jmin (7, degs); ++d)
            m.addItem (d + 1, Theory::progressionToText ({ d }, c.scale()) + "   " + Theory::diatonicChordName (c.key, c.scale(), d),
                       true, c.degreeAtBeat (bar * c.beatsPerBar() + 0.001) == d);
        m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (this).withMousePosition(), [this, bar] (int r)
        {
            if (r > 0 && onChordLaneEdit) onChordLaneEdit (bar, r - 1);
        });
        return;
    }
    if (downPos.y < headerH) return;

    // keyboard preview
    if (downPos.x < keyW)
    {
        drag = Drag::KeyPreview;
        previewOn (downPitch);
        return;
    }

    // any click in the grid also moves the playhead there (snapped), whatever the tool
    if (! e.mods.isPopupMenu() && downBeat >= 0.0 && downBeat < proc.getClip().lengthBeats)
        proc.seek (snapBeat (downBeat));

    beginGesture();
    bool edge = false;
    const int hit = noteAt (downPos, edge);

    if (e.mods.isPopupMenu() || tool == Tool::Erase)
    {
        drag = Drag::Erase;
        eraseAt (downPos);
        return;
    }

    if (tool == Tool::Paint)
    {
        drag = Drag::Paint;
        paintAt (downPos);
        previewOn (downPitch);
        return;
    }

    if (hit >= 0)
    {
        auto& n = work.notes[(size_t) hit];
        if (! n.selected && ! e.mods.isShiftDown() && ! e.mods.isCommandDown())
            for (auto& o : work.notes) o.selected = false;
        if (e.mods.isCommandDown()) n.selected = ! n.selected;
        else n.selected = true;
        drag = edge ? Drag::Resize : Drag::Move;
        dragOrigin = work.notes;
        lastLength = n.length;
        previewOn (n.pitch);
        if (onHover) onHover (Theory::noteName (n.pitch) + "  vel " + juce::String ((int) std::round (n.velocity * 127)));
        pushWork();
        repaint();
        return;
    }

    if (tool == Tool::Draw)
    {
        for (auto& o : work.notes) o.selected = false;
        Note n;
        n.pitch = downPitch;
        n.start = snapBeat (downBeat);
        n.length = snap > 0 ? juce::jmax (snap, lastLength) : lastLength;
        n.velocity = 0.8f;
        n.selected = true;
        if (n.start >= 0 && n.start < work.lengthBeats && n.pitch >= 0 && n.pitch < 128)
        {
            work.notes.push_back (n);
            dragOrigin = work.notes;
            drag = Drag::Create;
            previewOn (n.pitch);
            pushWork();
            repaint();
        }
        return;
    }

    // select tool on empty space -> marquee
    if (! e.mods.isShiftDown())
        for (auto& o : work.notes) o.selected = false;
    dragOrigin = work.notes;
    drag = Drag::Marquee;
    marquee = { downPos, downPos };
    pushWork();
    repaint();
}

void PianoRoll::mouseDrag (const juce::MouseEvent& e)
{
    const auto pos = e.getPosition();
    switch (drag)
    {
        case Drag::KeyPreview: previewOn (yToPitch (pos.y)); break;
        case Drag::Scrub: proc.seek (juce::jmax (0.0, xToBeat (pos.x))); repaint(); break;
        case Drag::LaneVel:
        case Drag::LaneGate:
        {
            const bool gate = drag == Drag::LaneGate;
            // a click on one stem keeps editing it until the mouse travels sideways: then paint
            if (! lanePainting && std::abs (pos.x - downPos.x) > 6) { lanePainting = true; laneLast = downPos; }
            if (lanePainting) lanePaintSegment (gate, laneLast, pos);
            else laneSet (gate, laneSingle, laneValueFromY (gate, pos.y));
            laneLast = pos;
            if (onHover)
            {
                const float v = laneValueFromY (gate, pos.y);
                onHover (gate ? "Gate " + juce::String ((int) std::round (v * 100.0f)) + "%"
                              : "Velocity " + juce::String ((int) std::round (v * 127.0f)));
            }
            pushWork();
            repaint();
            break;
        }
        case Drag::Erase: eraseAt (pos); break;
        case Drag::Paint: paintAt (pos); previewOn (yToPitch (pos.y)); break;
        case Drag::Marquee:
        {
            marquee = juce::Rectangle<int> (downPos, pos);
            const double b0 = xToBeat (marquee.getX()), b1 = xToBeat (marquee.getRight());
            const int p0 = yToPitch (marquee.getBottom()), p1 = yToPitch (marquee.getY());
            for (size_t i = 0; i < work.notes.size(); ++i)
            {
                auto& n = work.notes[i];
                const bool inside = n.end() > b0 && n.start < b1 && n.pitch >= p0 && n.pitch <= p1;
                n.selected = dragOrigin[i].selected || inside;
            }
            pushWork();
            repaint();
            break;
        }
        case Drag::Move:
        {
            double db = xToBeat (pos.x) - downBeat;
            if (! e.mods.isAltDown() && snap > 0) db = std::round (db / snap) * snap;
            const int dp = yToPitch (pos.y) - downPitch;
            for (size_t i = 0; i < work.notes.size(); ++i)
                if (dragOrigin[i].selected)
                {
                    work.notes[i].start = juce::jlimit (0.0, work.lengthBeats - 1.0e-3, dragOrigin[i].start + db);
                    work.notes[i].pitch = juce::jlimit (0, 127, dragOrigin[i].pitch + dp);
                }
            if (dp != 0) previewOn (juce::jlimit (0, 127, downPitch + dp));
            pushWork();
            repaint();
            break;
        }
        case Drag::Resize:
        case Drag::Create:
        {
            double db = xToBeat (pos.x) - downBeat;
            if (! e.mods.isAltDown() && snap > 0) db = std::round (db / snap) * snap;
            for (size_t i = 0; i < work.notes.size(); ++i)
                if (dragOrigin[i].selected)
                {
                    const double minLen = snap > 0 ? snap * 0.5 : 1.0 / 32.0;
                    work.notes[i].length = juce::jmax (minLen, dragOrigin[i].length + db);
                    lastLength = work.notes[i].length;
                }
            pushWork();
            repaint();
            break;
        }
        default: break;
    }
}

void PianoRoll::mouseUp (const juce::MouseEvent&)
{
    previewOff();
    // a plain click on empty grid space (no marquee drag) moves the playhead there
    if (drag == Drag::Marquee && marquee.getWidth() < 3 && marquee.getHeight() < 3)
        proc.seek (juce::jmax (0.0, snapBeat (downBeat)));
    if (drag != Drag::KeyPreview && drag != Drag::Scrub) endGesture();
    laneSingle.clear();
    drag = Drag::None;
    marquee = {};
    repaint();
}

void PianoRoll::mouseDoubleClick (const juce::MouseEvent& e)
{
    if (e.y < rulerH && e.x > keyW)   // bar ruler: select / deselect that bar
    {
        const auto& c = proc.getClip();
        const int bar = (int) std::floor (xToBeat (e.x) / c.beatsPerBar());
        if (bar >= 0 && bar < c.numBars() && onBarSelect) onBarSelect (bar);
        return;
    }
    if (tool != Tool::Select || e.y < headerH || e.x < keyW || e.y > gridArea().getBottom()) return;
    bool edge;
    beginGesture();
    const int hit = noteAt (e.getPosition(), edge);
    if (hit >= 0) work.notes.erase (work.notes.begin() + hit);
    else
    {
        Note n;
        n.pitch = yToPitch (e.y);
        n.start = snapBeat (xToBeat (e.x));
        n.length = juce::jmax (snap, lastLength);
        if (n.start < work.lengthBeats) work.notes.push_back (n);
    }
    endGesture();
}

void PianoRoll::mouseMove (const juce::MouseEvent& e)
{
    if (e.y < headerH)
    {
        if (onHover) onHover (e.y >= rulerH ? "Click a chord to change it" : "Click or drag to move the playhead");
        return;
    }
    if (velLane().contains (e.getPosition()) || gateLane().contains (e.getPosition()))
    {
        setMouseCursor (juce::MouseCursor::PointingHandCursor);
        const bool gate = gateLane().contains (e.getPosition());
        auto near = stemsNear (e.x);
        if (onHover)
        {
            if (! near.empty())
            {
                const auto& n = work.notes[(size_t) near.front()];
                onHover (Theory::noteName (n.pitch) + (gate ? "  gate " + juce::String ((int) std::round (n.gate * 100.0f)) + "%"
                                                            : "  vel " + juce::String ((int) std::round (n.velocity * 127.0f)))
                         + "   (click to set, click-drag across to paint)");
            }
            else onHover (gate ? "Gate: click-drag across notes to paint" : "Velocity: click-drag across notes to paint");
        }
        return;
    }
    if (e.y > gridArea().getBottom()) { updateCursor(); return; }
    bool edge;
    const int hit = noteAt (e.getPosition(), edge);
    if (tool == Tool::Select)
        setMouseCursor (hit >= 0 ? (edge ? juce::MouseCursor::LeftRightResizeCursor : juce::MouseCursor::DraggingHandCursor) : juce::MouseCursor::NormalCursor);
    if (onHover)
    {
        const int p = yToPitch (e.y);
        juce::String s = Theory::noteName (p);
        if (hit >= 0)
        {
            const auto& n = work.notes[(size_t) hit];
            s = Theory::noteName (n.pitch) + "  vel " + juce::String ((int) std::round (n.velocity * 127))
                + "  len " + juce::String (n.length, 2) + " beats";
        }
        else if (! Theory::isInScale (p, work.key, work.scale())) s << "  (outside scale)";
        onHover (s);
    }
}

void PianoRoll::mouseExit (const juce::MouseEvent&) { if (onHover) onHover ({}); }

void PianoRoll::mouseWheelMove (const juce::MouseEvent& e, const juce::MouseWheelDetails& w)
{
    bool edge;
    const int hit = noteAt (e.getPosition(), edge);
    if (e.mods.isAltDown() && hit >= 0)
    {
        // velocity edit with the wheel
        beginGesture();
        auto& n = work.notes[(size_t) hit];
        const bool sel = n.selected;
        for (auto& o : work.notes)
            if (&o == &n || (sel && o.selected))
                o.velocity = juce::jlimit (0.05f, 1.0f, o.velocity + w.deltaY * 0.25f);
        endGesture();
        return;
    }
    if (e.mods.isCommandDown())
    {
        const double anchor = xToBeat (e.x);
        zoomHorizontal (w.deltaY > 0 ? 1.15f : 1.0f / 1.15f);
        scrollBeat = juce::jmax (0.0, anchor - (e.x - keyW) / ppb);
        updateScrollbars();
        return;
    }
    if (e.mods.isShiftDown())
    {
        scrollBeat = juce::jmax (0.0, scrollBeat - (w.deltaY + w.deltaX) * 40.0 / ppb * 4.0);
    }
    else
    {
        if (std::abs (w.deltaX) > 0.0f) scrollBeat = juce::jmax (0.0, scrollBeat - w.deltaX * 160.0 / ppb);
        const double visible = gridArea().getHeight() / rowH;
        topPitch = juce::jlimit (visible, 128.0, topPitch + w.deltaY * 18.0);
    }
    updateScrollbars();
    repaint();
}

bool PianoRoll::keyPressed (const juce::KeyPress& k)
{
    auto edit = [this] (auto&& fn) { beginGesture(); fn (work); endGesture(); };
    if (k == juce::KeyPress::deleteKey || k == juce::KeyPress::backspaceKey) { edit ([] (Clip& c) { Transforms::deleteSelected (c); }); return true; }
    if (k == juce::KeyPress ('a', juce::ModifierKeys::commandModifier, 0)) { edit ([] (Clip& c) { Transforms::selectAll (c, true); }); return true; }
    if (k == juce::KeyPress ('d', juce::ModifierKeys::commandModifier, 0)) { edit ([] (Clip& c) { Transforms::duplicateSelected (c); }); return true; }
    if (k == juce::KeyPress (juce::KeyPress::escapeKey)) { edit ([] (Clip& c) { Transforms::selectAll (c, false); }); return true; }
    if (k == juce::KeyPress (juce::KeyPress::upKey))    { edit ([] (Clip& c) { Transforms::moveScale (c, 1); }); return true; }
    if (k == juce::KeyPress (juce::KeyPress::downKey))  { edit ([] (Clip& c) { Transforms::moveScale (c, -1); }); return true; }
    if (k == juce::KeyPress (juce::KeyPress::leftKey))  { edit ([] (Clip& c) { Transforms::moveTime (c, -1); }); return true; }
    if (k == juce::KeyPress (juce::KeyPress::rightKey)) { edit ([] (Clip& c) { Transforms::moveTime (c, 1); }); return true; }
    if (k == juce::KeyPress ('1')) { setTool (Tool::Select); return true; }
    if (k == juce::KeyPress ('2')) { setTool (Tool::Draw); return true; }
    if (k == juce::KeyPress ('3')) { setTool (Tool::Paint); return true; }
    if (k == juce::KeyPress ('4')) { setTool (Tool::Erase); return true; }
    return false;
}
} // namespace arp
