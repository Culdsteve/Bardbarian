#include "Widgets.h"

namespace arp
{
static const Theme& themeOf (juce::Component& c)
{
    if (auto* lf = dynamic_cast<FantasyLookAndFeel*> (&c.getLookAndFeel())) return lf->theme();
    return Themes::all().front();
}

void LockButton::paintButton (juce::Graphics& g, bool over, bool)
{
    const auto& t = themeOf (*this);
    auto b = getLocalBounds().toFloat().reduced (2.0f);
    const float s = juce::jmin (b.getWidth(), b.getHeight());
    auto r = juce::Rectangle<float> (s, s).withCentre (b.getCentre());
    const bool locked = getToggleState();
    auto col = locked ? t.accent2 : t.textDim.withAlpha (over ? 0.9f : 0.55f);

    auto body = r.withTrimmedTop (r.getHeight() * 0.45f);
    juce::Path shackle;
    const float sw = body.getWidth() * 0.6f;
    const float sx = body.getCentreX() - sw / 2;
    const float top = r.getY() + r.getHeight() * 0.08f;
    shackle.startNewSubPath (sx, body.getY());
    shackle.lineTo (sx, top + sw / 2);
    shackle.addArc (sx, top, sw, sw, -juce::MathConstants<float>::halfPi, juce::MathConstants<float>::halfPi);
    if (locked) shackle.lineTo (sx + sw, body.getY());
    else shackle.lineTo (sx + sw, top + sw * 0.55f);
    g.setColour (col);
    g.strokePath (shackle, juce::PathStrokeType (juce::jmax (1.2f, s * 0.1f)));
    g.fillRoundedRectangle (body, s * 0.1f);
    g.setColour (t.bg);
    g.fillEllipse (body.getCentreX() - s * 0.07f, body.getCentreY() - s * 0.08f, s * 0.14f, s * 0.14f);
}

void ArrowButton::paintButton (juce::Graphics& g, bool over, bool down)
{
    const auto& t = themeOf (*this);
    auto r = getLocalBounds().toFloat().reduced (1.0f);
    g.setColour (down ? t.accent : (over ? t.panel2.brighter (0.2f) : t.panel2));
    g.fillRoundedRectangle (r, 5.0f);
    g.setColour (t.outline);
    g.drawRoundedRectangle (r, 5.0f, 1.0f);

    // Draw an arrow pointing right, then rotate.
    const float s = juce::jmin (r.getWidth(), r.getHeight()) * 0.62f;
    juce::Path p;
    p.startNewSubPath (-s * 0.45f, 0);
    p.lineTo (s * 0.2f, 0);
    juce::Path head;
    head.addTriangle (s * 0.05f, -s * 0.36f, s * 0.5f, 0, s * 0.05f, s * 0.36f);
    float ang = 0;
    if (dir == Up) ang = -juce::MathConstants<float>::halfPi;
    if (dir == Down) ang = juce::MathConstants<float>::halfPi;
    if (dir == Left) ang = juce::MathConstants<float>::pi;
    auto tr = juce::AffineTransform::rotation (ang).translated (r.getCentreX(), r.getCentreY());
    g.setColour (down ? juce::Colours::white : t.accent2);
    juce::Path stroke;
    juce::PathStrokeType (s * 0.18f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded).createStrokedPath (stroke, p);
    stroke.applyTransform (tr);
    head.applyTransform (tr);
    g.fillPath (stroke);
    g.fillPath (head);
}

void UndoRedoButton::paintButton (juce::Graphics& g, bool over, bool down)
{
    const auto& t = themeOf (*this);
    auto r = getLocalBounds().toFloat().reduced (1.0f);
    const bool on = isEnabled();
    g.setColour (down ? t.accent : (over && on ? t.panel2.brighter (0.2f) : t.panel2));
    g.fillRoundedRectangle (r, 5.0f);
    g.setColour (t.outline);
    g.drawRoundedRectangle (r, 5.0f, 1.0f);

    // Undo: an arc sweeping over the top from right to left, ending in an arrowhead
    // that points down-left. Redo is the same picture mirrored.
    const float s = juce::jmin (r.getWidth(), r.getHeight());
    const float cx = r.getCentreX(), cy = r.getCentreY() + s * 0.1f, rad = s * 0.27f;
    juce::Path arc;
    arc.addCentredArc (cx, cy, rad, rad, 0.0f, juce::MathConstants<float>::pi * 0.62f, -juce::MathConstants<float>::halfPi, true);
    juce::Path stroke;
    juce::PathStrokeType (s * 0.1f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded).createStrokedPath (stroke, arc);
    const float hx = cx - rad, hy = cy, h = s * 0.17f;
    juce::Path head;
    head.addTriangle (hx - h, hy - h * 0.15f, hx + h, hy - h * 0.15f, hx, hy + h * 1.05f);
    if (redo)
    {
        auto flip = juce::AffineTransform::scale (-1.0f, 1.0f, cx, cy);
        stroke.applyTransform (flip);
        head.applyTransform (flip);
    }
    g.setColour ((down ? juce::Colours::white : t.accent2).withAlpha (on ? 1.0f : 0.3f));
    g.fillPath (stroke);
    g.fillPath (head);
}

// ============================================================================ icons
void IconButton::attach (juce::AudioProcessorValueTreeState& s, const juce::String& id)
{
    setClickingTogglesState (true);
    att = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment> (s, id, *this);
}

void IconButton::paintButton (juce::Graphics& g, bool over, bool down)
{
    const auto& t = themeOf (*this);
    auto r = getLocalBounds().toFloat().reduced (1.0f);
    const bool on = getToggleState();
    const bool enabled = isEnabled();
    if (! plain)
    {
        juce::Colour bg = t.panel2;
        if (on && getClickingTogglesState() && icon != Speaker) bg = (icon == Record || isDanger) ? t.danger : t.accent;
        if (over && enabled) bg = bg.brighter (0.15f);
        if (down) bg = bg.brighter (0.3f);
        g.setColour (bg);
        g.fillRoundedRectangle (r, 5.0f);
        g.setColour (on && getClickingTogglesState() && icon != Speaker ? bg.brighter (0.5f) : t.outline);
        g.drawRoundedRectangle (r, 5.0f, 1.0f);
    }
    const float s = juce::jmin (r.getWidth(), r.getHeight()) * (plain ? 0.9f : 0.68f);
    auto box = juce::Rectangle<float> (s, s).withCentre (r.getCentre());
    juce::Colour fg = t.accent2;
    if (icon == Record) fg = on ? juce::Colours::white : t.danger;
    else if (isDanger) fg = t.danger.brighter (0.3f);
    else if (on && getClickingTogglesState() && icon != Speaker) fg = juce::Colours::white;
    if (plain) fg = t.textDim;
    if (! enabled) fg = fg.withAlpha (0.3f);
    // Speaker: shows the sound state itself (waves = on, cross = off)
    drawIcon (g, icon, box, fg, plain ? t.bg : t.panel2, icon == Speaker ? on : true);
}

void IconButton::drawIcon (juce::Graphics& g, Icon icon, juce::Rectangle<float> b, juce::Colour fg, juce::Colour bg, bool on)
{
    const float s = b.getWidth(), x = b.getX(), y = b.getY();
    auto P = [x, y, s] (float u, float v) { return juce::Point<float> (x + u * s, y + v * s); };
    auto stroke = [&g, s] (const juce::Path& p, float w)
    {
        g.strokePath (p, juce::PathStrokeType (w * s, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    };
    g.setColour (fg);
    switch (icon)
    {
        case Play:
        {
            juce::Path p;
            p.addTriangle (P (0.2f, 0.08f), P (0.92f, 0.5f), P (0.2f, 0.92f));
            g.fillPath (p.createPathWithRoundedCorners (s * 0.06f));
            break;
        }
        case Stop:
            g.fillRoundedRectangle (juce::Rectangle<float> (P (0.14f, 0.14f), P (0.86f, 0.86f)), s * 0.08f);
            break;
        case Record:
            g.fillEllipse (juce::Rectangle<float> (P (0.1f, 0.1f), P (0.9f, 0.9f)));
            break;
        case Trash:
        {
            juce::Path lid;
            lid.startNewSubPath (P (0.1f, 0.22f)); lid.lineTo (P (0.9f, 0.22f));
            lid.startNewSubPath (P (0.38f, 0.22f)); lid.lineTo (P (0.4f, 0.08f)); lid.lineTo (P (0.6f, 0.08f)); lid.lineTo (P (0.62f, 0.22f));
            stroke (lid, 0.09f);
            juce::Path body;
            body.startNewSubPath (P (0.2f, 0.32f)); body.lineTo (P (0.27f, 0.94f)); body.lineTo (P (0.73f, 0.94f)); body.lineTo (P (0.8f, 0.32f));
            body.closeSubPath();
            g.fillPath (body.createPathWithRoundedCorners (s * 0.05f));
            g.setColour (bg);
            for (float u : { 0.39f, 0.5f, 0.61f })
                g.fillRect (juce::Rectangle<float> (P (u - 0.025f, 0.42f), P (u + 0.025f, 0.84f)));
            break;
        }
        case Eraser:
        {
            juce::Path e;   // a tilted block: dark tip + light body
            e.addRoundedRectangle (-0.42f, -0.17f, 0.84f, 0.34f, 0.06f);
            auto tr = juce::AffineTransform::scale (s).rotated (-juce::MathConstants<float>::pi / 4.0f).translated (P (0.5f, 0.46f));
            juce::Path tip;
            tip.addRoundedRectangle (-0.42f, -0.17f, 0.34f, 0.34f, 0.06f);
            e.applyTransform (tr);
            tip.applyTransform (tr);
            g.strokePath (e, juce::PathStrokeType (s * 0.08f));
            g.fillPath (tip);
            juce::Path base;
            base.startNewSubPath (P (0.12f, 0.93f)); base.lineTo (P (0.9f, 0.93f));
            stroke (base, 0.07f);
            break;
        }
        case Brush:
        {
            juce::Path handle;
            handle.startNewSubPath (P (0.9f, 0.08f)); handle.lineTo (P (0.52f, 0.5f));
            stroke (handle, 0.12f);
            juce::Path ferrule;
            ferrule.startNewSubPath (P (0.55f, 0.47f)); ferrule.lineTo (P (0.43f, 0.6f));
            stroke (ferrule, 0.2f);
            juce::Path tip;   // bristles: a curved blob ending in a point
            tip.startNewSubPath (P (0.36f, 0.52f));
            tip.quadraticTo (P (0.5f, 0.62f), P (0.47f, 0.68f));
            tip.quadraticTo (P (0.38f, 0.9f), P (0.06f, 0.94f));
            tip.quadraticTo (P (0.18f, 0.78f), P (0.22f, 0.64f));
            tip.closeSubPath();
            g.fillPath (tip);
            break;
        }
        case Pencil:
        {
            juce::Path body;
            body.addRectangle (-0.12f, -0.3f, 0.24f, 0.6f);
            juce::Path tip;
            tip.addTriangle (-0.12f, 0.33f, 0.12f, 0.33f, 0.0f, 0.55f);
            juce::Path cap;
            cap.addRoundedRectangle (-0.12f, -0.5f, 0.24f, 0.16f, 0.05f);
            auto tr = juce::AffineTransform::scale (s).rotated (juce::MathConstants<float>::pi / 4.0f).translated (P (0.54f, 0.46f));
            body.applyTransform (tr); tip.applyTransform (tr); cap.applyTransform (tr);
            g.fillPath (body); g.fillPath (tip); g.fillPath (cap);
            break;
        }
        case Speaker:
        {
            juce::Path sp;
            sp.startNewSubPath (P (0.06f, 0.36f)); sp.lineTo (P (0.24f, 0.36f)); sp.lineTo (P (0.5f, 0.12f));
            sp.lineTo (P (0.5f, 0.88f)); sp.lineTo (P (0.24f, 0.64f)); sp.lineTo (P (0.06f, 0.64f));
            sp.closeSubPath();
            g.fillPath (sp.createPathWithRoundedCorners (s * 0.03f));
            juce::Path w;
            if (on)
            {
                w.addCentredArc (x + 0.52f * s, y + 0.5f * s, 0.16f * s, 0.16f * s, 0.0f, 0.75f, 2.4f, true);
                w.addCentredArc (x + 0.52f * s, y + 0.5f * s, 0.34f * s, 0.34f * s, 0.0f, 0.8f, 2.35f, true);
            }
            else
            {
                w.startNewSubPath (P (0.64f, 0.34f)); w.lineTo (P (0.94f, 0.66f));
                w.startNewSubPath (P (0.94f, 0.34f)); w.lineTo (P (0.64f, 0.66f));
            }
            stroke (w, 0.08f);
            break;
        }
        case Skull:
        {
            juce::Path bones;   // crossbones behind the skull
            bones.startNewSubPath (P (0.1f, 0.62f)); bones.lineTo (P (0.9f, 0.96f));
            bones.startNewSubPath (P (0.9f, 0.62f)); bones.lineTo (P (0.1f, 0.96f));
            stroke (bones, 0.08f);
            for (auto pt : { P (0.08f, 0.62f), P (0.92f, 0.62f), P (0.08f, 0.96f), P (0.92f, 0.96f) })
                g.fillEllipse (pt.x - 0.06f * s, pt.y - 0.06f * s, 0.12f * s, 0.12f * s);
            g.fillEllipse (juce::Rectangle<float> (P (0.2f, 0.02f), P (0.8f, 0.6f)));
            g.fillRoundedRectangle (juce::Rectangle<float> (P (0.32f, 0.45f), P (0.68f, 0.76f)), s * 0.06f);
            g.setColour (bg);
            g.fillEllipse (juce::Rectangle<float> (P (0.29f, 0.24f), P (0.46f, 0.43f)));
            g.fillEllipse (juce::Rectangle<float> (P (0.54f, 0.24f), P (0.71f, 0.43f)));
            juce::Path nose;
            nose.addTriangle (P (0.5f, 0.45f), P (0.45f, 0.56f), P (0.55f, 0.56f));
            g.fillPath (nose);
            for (float u : { 0.42f, 0.5f, 0.58f })
                g.fillRect (juce::Rectangle<float> (P (u - 0.015f, 0.63f), P (u + 0.015f, 0.76f)));
            break;
        }
        case Square:
            g.drawRoundedRectangle (juce::Rectangle<float> (P (0.12f, 0.12f), P (0.88f, 0.88f)), s * 0.06f, s * 0.1f);
            g.fillRect (juce::Rectangle<float> (P (0.12f, 0.12f), P (0.88f, 0.28f)));
            break;
        case Keyboard:
        {
            auto body = juce::Rectangle<float> (P (0.04f, 0.18f), P (0.96f, 0.84f));
            g.drawRoundedRectangle (body, s * 0.04f, s * 0.07f);
            for (int k = 1; k < 5; ++k)
            {
                const float u = 0.04f + 0.92f * (float) k / 5.0f;
                g.drawLine (x + u * s, y + 0.2f * s, x + u * s, y + 0.82f * s, s * 0.05f);
            }
            for (int k : { 1, 2, 4 })
            {
                const float u = 0.04f + 0.92f * (float) k / 5.0f;
                g.fillRect (juce::Rectangle<float> (P (u - 0.06f, 0.18f), P (u + 0.06f, 0.56f)));
            }
            break;
        }
        case Clock:
        {
            g.drawEllipse (juce::Rectangle<float> (P (0.08f, 0.08f), P (0.92f, 0.92f)), s * 0.08f);
            juce::Path h;
            h.startNewSubPath (P (0.5f, 0.22f)); h.lineTo (P (0.5f, 0.5f)); h.lineTo (P (0.7f, 0.62f));
            stroke (h, 0.08f);
            break;
        }
        case FatUp:
        case FatDown:
        {
            juce::Path a;
            a.startNewSubPath (P (0.5f, 0.04f));
            a.lineTo (P (0.96f, 0.5f)); a.lineTo (P (0.7f, 0.5f)); a.lineTo (P (0.7f, 0.96f));
            a.lineTo (P (0.3f, 0.96f)); a.lineTo (P (0.3f, 0.5f)); a.lineTo (P (0.04f, 0.5f));
            a.closeSubPath();
            if (icon == FatDown) a.applyTransform (juce::AffineTransform::verticalFlip (y * 2.0f + s));
            g.fillPath (a.createPathWithRoundedCorners (s * 0.05f));
            break;
        }
        case Pointer:
        {
            juce::Path a;
            a.startNewSubPath (P (0.22f, 0.04f)); a.lineTo (P (0.22f, 0.8f)); a.lineTo (P (0.4f, 0.64f));
            a.lineTo (P (0.54f, 0.96f)); a.lineTo (P (0.66f, 0.9f)); a.lineTo (P (0.52f, 0.6f)); a.lineTo (P (0.78f, 0.58f));
            a.closeSubPath();
            g.fillPath (a);
            break;
        }
        case SmallDice:
        {
            auto d = juce::Rectangle<float> (P (0.08f, 0.08f), P (0.92f, 0.92f));
            g.fillRoundedRectangle (d, s * 0.16f);
            g.setColour (bg);
            for (auto pt : { P (0.3f, 0.3f), P (0.7f, 0.3f), P (0.5f, 0.5f), P (0.3f, 0.7f), P (0.7f, 0.7f) })
                g.fillEllipse (pt.x - 0.075f * s, pt.y - 0.075f * s, 0.15f * s, 0.15f * s);
            break;
        }
    }
}

void DiceButton::paintButton (juce::Graphics& g, bool over, bool down)
{
    const auto& t = themeOf (*this);
    auto b = getLocalBounds().toFloat().reduced (4.0f);
    const float s = juce::jmin (b.getWidth(), b.getHeight());
    auto r = juce::Rectangle<float> (s, s).withCentre (b.getCentre());
    if (down) r = r.reduced (2.0f);

    // glow
    g.setColour (t.accent.withAlpha (over ? 0.35f : 0.18f));
    g.fillRoundedRectangle (r.expanded (3.0f), s * 0.22f);
    juce::ColourGradient grad (t.accent.brighter (0.3f), r.getX(), r.getY(), t.accent.darker (0.5f), r.getRight(), r.getBottom(), false);
    g.setGradientFill (grad);
    g.fillRoundedRectangle (r, s * 0.2f);
    g.setColour (t.accent2);
    g.drawRoundedRectangle (r, s * 0.2f, 2.0f);

    const float pip = s * 0.13f;
    auto at = [&] (float fx, float fy)
    {
        g.fillEllipse (r.getX() + r.getWidth() * fx - pip / 2, r.getY() + r.getHeight() * fy - pip / 2, pip, pip);
    };
    g.setColour (juce::Colours::white);
    const float a = 0.27f, m = 0.5f, z = 0.73f;
    switch (face)
    {
        case 1: at (m, m); break;
        case 2: at (a, a); at (z, z); break;
        case 3: at (a, a); at (m, m); at (z, z); break;
        case 4: at (a, a); at (z, a); at (a, z); at (z, z); break;
        case 5: at (a, a); at (z, a); at (m, m); at (a, z); at (z, z); break;
        default: at (a, a); at (z, a); at (a, m); at (z, m); at (a, z); at (z, z); break;
    }
}

LabeledKnob::LabeledKnob (juce::AudioProcessorValueTreeState& s, const juce::String& id, const juce::String& cap, bool withLock)
    : hasLock (withLock), caption (cap)
{
    slider.setSliderStyle (juce::Slider::RotaryHorizontalVerticalDrag);
    slider.setTextBoxStyle (juce::Slider::TextBoxBelow, false, 70, 16);
    slider.setPopupDisplayEnabled (false, false, nullptr);
    addAndMakeVisible (slider);
    if (hasLock) addAndMakeVisible (lock);
    att = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (s, id, slider);
    if (auto* p = s.getParameter (id)) slider.setTooltip (p->getName (64));
}

void LabeledKnob::resized()
{
    auto r = getLocalBounds();
    auto top = r.removeFromTop (18);
    if (hasLock) lock.setBounds (top.removeFromRight (18));
    slider.setBounds (r);
}

void LabeledKnob::paint (juce::Graphics& g)
{
    const auto& t = themeOf (*this);
    g.setColour (t.textDim);
    g.setFont (juce::Font (juce::FontOptions (13.0f, juce::Font::bold)));
    g.drawText (caption.toUpperCase(), getLocalBounds().removeFromTop (18).withTrimmedRight (hasLock ? 18 : 0), juce::Justification::centred);
}

ParamToggle::ParamToggle (juce::AudioProcessorValueTreeState& s, const juce::String& id, const juce::String& text)
{
    setButtonText (text);
    setClickingTogglesState (true);
    att = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment> (s, id, *this);
}

void MidiDragZone::paint (juce::Graphics& g)
{
    const auto& t = themeOf (*this);
    auto r = getLocalBounds().toFloat().reduced (1.0f);
    g.setColour (t.panel2);
    g.fillRoundedRectangle (r, 5.0f);
    const float dash[] = { 4.0f, 3.0f };
    juce::Path p;
    p.addRoundedRectangle (r, 5.0f);
    juce::Path d;
    juce::PathStrokeType (1.2f).createDashedStroke (d, p, dash, 2);
    g.setColour (t.accent2);
    g.fillPath (d);
    g.setFont (juce::Font (juce::FontOptions (12.5f, juce::Font::bold)));
    g.setColour (t.text);
    g.drawFittedText ("DRAG MIDI", getLocalBounds().reduced (3), juce::Justification::centred, 2);
}

void MidiDragZone::mouseDrag (const juce::MouseEvent& e)
{
    if (dragging || e.getDistanceFromDragStart() < 6 || ! makeFile) return;
    dragging = true;
    auto f = makeFile();
    if (f.existsAsFile())
        juce::DragAndDropContainer::performExternalDragDropOfFiles ({ f.getFullPathName() }, false, this, [this] { dragging = false; });
}

void drawSection (juce::Graphics& g, juce::Rectangle<int> r, const juce::String& title, const Theme& t)
{
    g.setColour (t.panel);
    g.fillRoundedRectangle (r.toFloat(), 8.0f);
    g.setColour (t.outline.withAlpha (0.8f));
    g.drawRoundedRectangle (r.toFloat().reduced (0.5f), 8.0f, 1.0f);
    if (title.isNotEmpty())
    {
        g.setColour (t.accent2.withAlpha (0.85f));
        g.setFont (juce::Font (juce::FontOptions (11.5f, juce::Font::bold)));
        g.drawText (title.toUpperCase(), r.reduced (10, 3).removeFromTop (14), juce::Justification::topLeft);
    }
}
} // namespace arp
