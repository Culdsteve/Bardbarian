#include "PluginEditor.h"

using namespace juce;

namespace
{
const Colour kBg (0xff15110e);
const Colour kPanel (0xff221b16);
const Colour kPanelEdge (0xff4a3826);
const Colour kBronze (0xffc8913f);
const Colour kBronzeDim (0xff6e5231);
const Colour kText (0xffeadbc2);
const Colour kTextDim (0xff9c8a70);

const char* kSubtitles[] = { "Ch 1  |  dark, round", "Ch 2  |  bright, edgy", "Ch 3  |  buzzy",
                             "Ch 4  |  deep, soft-edged", "Ch 5  |  D2 / A2 modal" };
} // namespace

// ---------------------------------------------------------------------------
BardLookAndFeel::BardLookAndFeel()
{
    setColour (Slider::textBoxTextColourId, kText);
    setColour (Slider::textBoxOutlineColourId, Colours::transparentBlack);
    setColour (Label::textColourId, kText);
    setColour (ComboBox::backgroundColourId, kPanel);
    setColour (ComboBox::outlineColourId, kPanelEdge);
    setColour (ComboBox::textColourId, kText);
    setColour (ComboBox::arrowColourId, kBronze);
    setColour (PopupMenu::backgroundColourId, kPanel);
    setColour (PopupMenu::textColourId, kText);
    setColour (PopupMenu::highlightedBackgroundColourId, kBronzeDim);
    setColour (TextButton::buttonColourId, kBronzeDim);
    setColour (TextButton::buttonOnColourId, kBronze);
    setColour (TextButton::textColourOffId, kText);
    setColour (TextButton::textColourOnId, kBg);
    setColour (ToggleButton::textColourId, kText);
    setColour (ToggleButton::tickColourId, kBronze);
    setColour (ToggleButton::tickDisabledColourId, kTextDim);
}

void BardLookAndFeel::drawRotarySlider (Graphics& g, int x, int y, int w, int h, float pos,
                                        float startAngle, float endAngle, Slider&)
{
    auto bounds = Rectangle<int> (x, y, w, h).toFloat().reduced (4.0f);
    const float radius = jmin (bounds.getWidth(), bounds.getHeight()) * 0.5f;
    const auto centre = bounds.getCentre();
    const float angle = startAngle + pos * (endAngle - startAngle);
    const float lineW = jmax (2.5f, radius * 0.16f);
    const float arcR = radius - lineW * 0.5f;

    Path track;
    track.addCentredArc (centre.x, centre.y, arcR, arcR, 0.0f, startAngle, endAngle, true);
    g.setColour (kPanelEdge);
    g.strokePath (track, PathStrokeType (lineW, PathStrokeType::curved, PathStrokeType::rounded));

    Path value;
    value.addCentredArc (centre.x, centre.y, arcR, arcR, 0.0f, startAngle, angle, true);
    g.setColour (kBronze);
    g.strokePath (value, PathStrokeType (lineW, PathStrokeType::curved, PathStrokeType::rounded));

    const float knobR = arcR - lineW * 1.2f;
    g.setGradientFill (ColourGradient (Colour (0xff3a2e24), centre.x, centre.y - knobR,
                                       Colour (0xff1a1410), centre.x, centre.y + knobR, false));
    g.fillEllipse (Rectangle<float> (knobR * 2, knobR * 2).withCentre (centre));

    Path pointer;
    pointer.addRoundedRectangle (-1.5f, -knobR, 3.0f, knobR * 0.55f, 1.5f);
    g.setColour (kText);
    g.fillPath (pointer, AffineTransform::rotation (angle).translated (centre));
}

// ---------------------------------------------------------------------------
KnobWithLabel::KnobWithLabel (AudioProcessorValueTreeState& state, const String& paramId, const String& caption)
{
    slider.setSliderStyle (Slider::RotaryHorizontalVerticalDrag);
    slider.setTextBoxStyle (Slider::TextBoxBelow, false, 64, 16);
    slider.setPopupDisplayEnabled (false, false, nullptr);
    addAndMakeVisible (slider);
    label.setText (caption, dontSendNotification);
    label.setJustificationType (Justification::centred);
    label.setFont (FontOptions (12.0f, Font::bold));
    label.setColour (Label::textColourId, kTextDim);
    addAndMakeVisible (label);
    attachment = std::make_unique<AudioProcessorValueTreeState::SliderAttachment> (state, paramId, slider);
    slider.setNumDecimalPlacesToDisplay (2);
}

void KnobWithLabel::resized()
{
    auto r = getLocalBounds();
    label.setBounds (r.removeFromTop (16));
    slider.setBounds (r);
}

// ---------------------------------------------------------------------------
InstrumentPanel::InstrumentPanel (BardbarianProcessor& p, int i)
    : title (bard::instrumentName (i)), subtitle (kSubtitles[i])
{
    auto& s = p.apvts;
    level = std::make_unique<KnobWithLabel> (s, BardbarianProcessor::paramId (i, "level"), "Level");
    pan = std::make_unique<KnobWithLabel> (s, BardbarianProcessor::paramId (i, "pan"), "Pan");
    bright = std::make_unique<KnobWithLabel> (s, BardbarianProcessor::paramId (i, "bright"), i == bard::Timpani ? "Mallet" : "Brightness");
    attack = std::make_unique<KnobWithLabel> (s, BardbarianProcessor::paramId (i, "attack"), i == bard::Timpani ? "Softness" : "Attack");
    release = std::make_unique<KnobWithLabel> (s, BardbarianProcessor::paramId (i, "release"), i == bard::Timpani ? "Ring" : "Release");
    for (auto* k : { level.get(), pan.get(), bright.get(), attack.get(), release.get() })
        addAndMakeVisible (k);
}

void InstrumentPanel::paint (Graphics& g)
{
    auto r = getLocalBounds().toFloat().reduced (1.0f);
    g.setColour (kPanel);
    g.fillRoundedRectangle (r, 8.0f);
    g.setColour (kPanelEdge);
    g.drawRoundedRectangle (r, 8.0f, 1.2f);
    g.setColour (kBronze);
    g.setFont (FontOptions (16.0f, Font::bold));
    g.drawText (title.toUpperCase(), getLocalBounds().removeFromTop (30).withTrimmedTop (8), Justification::centred);
    g.setColour (kTextDim);
    g.setFont (FontOptions (11.0f));
    g.drawText (subtitle, getLocalBounds().withTrimmedTop (30).removeFromTop (16), Justification::centred);
}

void InstrumentPanel::resized()
{
    auto r = getLocalBounds().reduced (8).withTrimmedTop (44);
    const int rowH = r.getHeight() / 3;
    auto row1 = r.removeFromTop (rowH);
    auto row2 = r.removeFromTop (rowH);
    auto row3 = r;
    level->setBounds (row1.removeFromLeft (row1.getWidth() / 2).reduced (2));
    pan->setBounds (row1.reduced (2));
    bright->setBounds (row2.removeFromLeft (row2.getWidth() / 2).reduced (2));
    attack->setBounds (row2.reduced (2));
    release->setBounds (row3.withSizeKeepingCentre (row3.getWidth() / 2, row3.getHeight()).reduced (2));
}

// ---------------------------------------------------------------------------
BardbarianEditor::BardbarianEditor (BardbarianProcessor& p) : AudioProcessorEditor (&p), proc (p)
{
    setLookAndFeel (&lnf);

    for (int i = 0; i < bard::NumInstruments; ++i)
        addAndMakeVisible (panels.add (new InstrumentPanel (p, i)));

    reverbSize = std::make_unique<KnobWithLabel> (p.apvts, "reverb_size", "Reverb Size");
    reverbMix = std::make_unique<KnobWithLabel> (p.apvts, "reverb_mix", "Reverb Wet/Dry");
    master = std::make_unique<KnobWithLabel> (p.apvts, "master", "Master");
    addAndMakeVisible (*reverbSize);
    addAndMakeVisible (*reverbMix);
    addAndMakeVisible (*master);

    presetLabel.setText ("Preset", dontSendNotification);
    presetLabel.setColour (Label::textColourId, kTextDim);
    addAndMakeVisible (presetLabel);
    for (int i = 0; i < p.getNumPrograms(); ++i)
        presetBox.addItem (p.getProgramName (i), i + 1);
    presetBox.setSelectedId (p.getCurrentProgram() + 1, dontSendNotification);
    presetBox.onChange = [this] { proc.setCurrentProgram (presetBox.getSelectedId() - 1); };
    addAndMakeVisible (presetBox);

    // MIDI player controls: shown in the standalone app
    const bool standalone = p.isStandalone();
    loadPlayButton.onClick = [this] { chooseAndPlay(); };
    playButton.onClick = [this] { proc.startPlayback(); };
    stopButton.onClick = [this] { proc.stopPlayback(); };
    loopToggle.setToggleState (p.isLooping(), dontSendNotification);
    loopToggle.onClick = [this] { proc.setLooping (loopToggle.getToggleState()); };
    fileLabel.setColour (Label::textColourId, kTextDim);
    fileLabel.setFont (FontOptions (12.0f));
    positionLabel.setColour (Label::textColourId, kBronze);
    positionLabel.setFont (FontOptions (13.0f, Font::bold));
    positionLabel.setJustificationType (Justification::centredRight);
    for (Component* c : std::initializer_list<Component*> { &loadPlayButton, &playButton, &stopButton, &loopToggle, &fileLabel, &positionLabel })
        addChildComponent (c), c->setVisible (standalone);

    setSize (1080, 560);
    startTimerHz (15);
}

BardbarianEditor::~BardbarianEditor()
{
    setLookAndFeel (nullptr);
}

void BardbarianEditor::chooseAndPlay()
{
    chooser = std::make_unique<FileChooser> ("Load a MIDI file", File(), "*.mid;*.midi");
    chooser->launchAsync (FileBrowserComponent::openMode | FileBrowserComponent::canSelectFiles,
                          [this] (const FileChooser& fc) {
                              const auto file = fc.getResult();
                              if (! file.existsAsFile()) return;
                              String err;
                              if (proc.loadMidiFile (file, err))
                                  proc.startPlayback();
                              else
                                  AlertWindow::showMessageBoxAsync (MessageBoxIconType::WarningIcon, "Bardbarian", err);
                          });
}

void BardbarianEditor::timerCallback()
{
    if (! proc.isStandalone()) return;
    const auto name = proc.getLoadedFileName();
    fileLabel.setText (name.isEmpty() ? "No MIDI file loaded" : name, dontSendNotification);
    playButton.setEnabled (name.isNotEmpty());
    stopButton.setEnabled (proc.isPlaying());
    if (proc.isPlaying() && proc.getLoopLengthSeconds() > 0)
    {
        const double loopLen = proc.getLoopLengthSeconds();
        const double t = std::fmod (proc.getPlaybackPositionSeconds(), loopLen);
        const double beats = t / loopLen * 32.0; // 8 bars of 4/4 for the cue; generic files show seconds too
        positionLabel.setText (String (t, 2) + " s   |   bar " + String ((int) (beats / 4.0) + 1), dontSendNotification);
    }
    else
        positionLabel.setText ("stopped", dontSendNotification);

    if (presetBox.getSelectedId() != proc.getCurrentProgram() + 1)
        presetBox.setSelectedId (proc.getCurrentProgram() + 1, dontSendNotification);
}

void BardbarianEditor::paint (Graphics& g)
{
    g.fillAll (kBg);
    auto header = getLocalBounds().removeFromTop (64);
    g.setGradientFill (ColourGradient (Colour (0xff2c2017), 0, 0, kBg, 0, 64, false));
    g.fillRect (header);
    g.setColour (kBronze);
    g.setFont (FontOptions (26.0f, Font::bold));
    g.drawText ("BARDBARIAN", header.withTrimmedLeft (18).removeFromLeft (220), Justification::centredLeft);
    g.setColour (kTextDim);
    g.setFont (FontOptions (12.0f));
    g.drawText ("Synthesized battle orchestra  |  brass + modal timpani", header.withTrimmedLeft (20).withTrimmedTop (40), Justification::topLeft);

    auto globalArea = getLocalBounds().removeFromBottom (120).reduced (10, 6);
    g.setColour (kPanel);
    g.fillRoundedRectangle (globalArea.toFloat(), 8.0f);
    g.setColour (kPanelEdge);
    g.drawRoundedRectangle (globalArea.toFloat(), 8.0f, 1.2f);
    g.setColour (kBronze);
    g.setFont (FontOptions (15.0f, Font::bold));
    g.drawText ("HALL  &  MASTER", globalArea.removeFromLeft (170), Justification::centred);
    g.setColour (kTextDim);
    g.setFont (FontOptions (11.0f));
    g.drawText ("Seating: horns L-C  |  trumpets R  |  low brass C-R  |  timpani rear  |  limiter -1 dBFS",
                getLocalBounds().removeFromBottom (126).reduced (24, 0).removeFromBottom (18).translated (0, 0), Justification::centredRight);
}

void BardbarianEditor::resized()
{
    auto r = getLocalBounds();
    auto header = r.removeFromTop (64).reduced (14, 12);

    // header (right side): preset + standalone transport
    auto right = header.removeFromRight (720);
    if (proc.isStandalone())
    {
        positionLabel.setBounds (right.removeFromRight (150));
        loopToggle.setBounds (right.removeFromRight (70));
        stopButton.setBounds (right.removeFromRight (60).reduced (3, 0));
        playButton.setBounds (right.removeFromRight (60).reduced (3, 0));
        loadPlayButton.setBounds (right.removeFromRight (150).reduced (3, 0));
    }
    presetBox.setBounds (right.removeFromRight (220).reduced (4, 0));
    presetLabel.setBounds (right.removeFromRight (50));
    if (proc.isStandalone())
        fileLabel.setBounds (getLocalBounds().removeFromTop (64).withTrimmedLeft (240).withTrimmedTop (42).withWidth (400));

    auto global = r.removeFromBottom (120).reduced (10, 6);
    global.removeFromLeft (170);
    auto knobs = global.reduced (6).withTrimmedBottom (14);
    const int kw = 110;
    reverbSize->setBounds (knobs.removeFromLeft (kw));
    reverbMix->setBounds (knobs.removeFromLeft (kw));
    master->setBounds (knobs.removeFromLeft (kw));

    auto panelsArea = r.reduced (8, 4);
    const int w = panelsArea.getWidth() / bard::NumInstruments;
    for (auto* p : panels)
        p->setBounds (panelsArea.removeFromLeft (w).reduced (3));
}
