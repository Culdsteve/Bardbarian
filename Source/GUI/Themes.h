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
    /** Orchestral sections (0 Strings, 1 Woodwinds, 2 Brass, 3 Drums): one fixed hue each. */
    inline juce::Colour sectionColour (const Theme& t, int section)
    {
        static const float hues[] = { 0.0f, 0.36f, 0.12f, 0.78f };
        const float b = juce::jlimit (0.7f, 0.95f, t.note.getBrightness() + 0.1f);
        return juce::Colour::fromHSV (hues[juce::jlimit (0, 3, section)], 0.62f, b, 1.0f);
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
