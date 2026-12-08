#pragma once
#include <juce_gui_basics/juce_gui_basics.h>
#include <juce_audio_utils/juce_audio_utils.h>

namespace arp
{
struct Theme
{
    juce::String name;
    juce::Colour bg, panel, panel2, outline, accent, accent2, text, textDim, gridBar, gridBeat, gridStep,
                 rowBlack, note, noteSel, playhead, danger;
};

namespace Themes
{
    const std::vector<Theme>& all();
    const Theme& byName (const juce::String&);
    /** Bass notes: the theme's note colour turned to the opposite hue, so the bass always stands out. */
    inline juce::Colour bassColour (const Theme& t)
    {
        auto c = t.note.withRotatedHue (0.5f);
        return c.withSaturation (juce::jmax (0.55f, c.getSaturation())).withBrightness (juce::jmax (0.75f, c.getBrightness()));
    }
    /** Drum hits: a third colour, a quarter turn away from the notes (and the bass). */
    inline juce::Colour drumsColour (const Theme& t)
    {
        auto c = t.note.withRotatedHue (0.25f);
        return c.withSaturation (juce::jmax (0.65f, c.getSaturation())).withBrightness (juce::jmax (0.85f, c.getBrightness()));
    }
}

class FantasyLookAndFeel : public juce::LookAndFeel_V4
{
public:
    FantasyLookAndFeel();
    void setTheme (const Theme&);
    const Theme& theme() const { return t; }

    void drawRotarySlider (juce::Graphics&, int x, int y, int w, int h, float pos, float start, float end, juce::Slider&) override;
    void drawButtonBackground (juce::Graphics&, juce::Button&, const juce::Colour&, bool over, bool down) override;
    void drawButtonText (juce::Graphics&, juce::TextButton&, bool over, bool down) override;
    void drawComboBox (juce::Graphics&, int w, int h, bool down, int bx, int by, int bw, int bh, juce::ComboBox&) override;
    juce::Font getComboBoxFont (juce::ComboBox&) override;
    juce::Font getTextButtonFont (juce::TextButton&, int h) override;
    juce::Font getLabelFont (juce::Label&) override;
    void drawTabButton (juce::TabBarButton&, juce::Graphics&, bool over, bool down) override;
    void drawLinearSlider (juce::Graphics&, int x, int y, int w, int h, float pos, float minP, float maxP, juce::Slider::SliderStyle, juce::Slider&) override;
    juce::Font getPopupMenuFont() override;

    static juce::Font titleFont (float h);
private:
    Theme t;
};
} // namespace arp
