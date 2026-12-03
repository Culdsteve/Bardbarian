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

const char* kSuffix[9] = { "level", "pan", "bright", "attack", "release", "ensemble", "drive", "vibrato", "tone" };

const char* kInstInfo[bard::NumInstruments] = {
    "Virtual-analog unison x5, dark low-pass, bell formants 400 / 1000 Hz. Velocity above 110 = marcato 'blat' with lip scoop.",
    "Unison x3, pulse-heavy and bright, formants 1250 / 2700 Hz. Velocity above 110 = marcato.",
    "Unison x4, narrow pulse through a resonant filter, formants 520 / 1350 Hz: buzzy and heavy.",
    "Unison x3, deep saw, soft edge, formants 230 / 620 Hz.",
    "Modal membrane: 7 resonators, mallet pulse + felt noise, hard hits glide down in pitch. Tone = tuning +/- 2 semitones.",
    "Celli + basses: unison x6 with bow noise and body resonances 260 / 1150 Hz.",
    "Violins + violas: unison x7, wide ensemble, body 450 / 2600 Hz, delayed vibrato.",
    "SATB choir: unison x6 into a vowel formant bank (CC20: 0 A, 1 E, 2 I, 3 O, 4 U). Accents add a barked consonant.",
    "Solo oboe / English horn: narrow pulse reed, nasal formants 1100 / 2900 Hz, warm vibrato.",
    "Modal kit on channel 10: 36 gran cassa, 38/40 snare, 41-48 toms and tenor drum, 49 cymbal, 52 tam-tam, 54/56 anvils. Tone = tuning.",
    "Solo flute: dark filtered oscillator with air noise.",
};

void styleCombo (ComboBox& b)
{
    b.setJustificationType (Justification::centredLeft);
}

void caption (Label& l, const String& text)
{
    l.setText (text, dontSendNotification);
    l.setFont (FontOptions (12.0f, Font::bold));
    l.setColour (Label::textColourId, kTextDim);
}
} // namespace

// ---------------------------------------------------------------------------
BardLookAndFeel::BardLookAndFeel()
{
    setColour (Slider::textBoxTextColourId, kText);
    setColour (Slider::textBoxOutlineColourId, Colours::transparentBlack);
    setColour (Slider::trackColourId, kBronze);
    setColour (Slider::backgroundColourId, kPanelEdge);
    setColour (Slider::thumbColourId, kText);
    setColour (Label::textColourId, kText);
    setColour (ComboBox::backgroundColourId, kPanel.brighter (0.05f));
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
    setColour (TextEditor::backgroundColourId, kPanel.brighter (0.05f));
    setColour (TextEditor::outlineColourId, kPanelEdge);
    setColour (TextEditor::textColourId, kText);
    setColour (TooltipWindow::backgroundColourId, kPanel);
    setColour (TooltipWindow::textColourId, kText);
    setColour (TooltipWindow::outlineColourId, kBronzeDim);
}

void BardLookAndFeel::drawRotarySlider (Graphics& g, int x, int y, int w, int h, float pos,
                                        float startAngle, float endAngle, Slider& s)
{
    auto bounds = Rectangle<int> (x, y, w, h).toFloat().reduced (4.0f);
    const float radius = jmin (bounds.getWidth(), bounds.getHeight()) * 0.5f;
    const auto centre = bounds.getCentre();
    const float angle = startAngle + pos * (endAngle - startAngle);
    const float lineW = jmax (2.5f, radius * 0.16f);
    const float arcR = radius - lineW * 0.5f;
    const float alpha = s.isEnabled() ? 1.0f : 0.3f;

    Path track;
    track.addCentredArc (centre.x, centre.y, arcR, arcR, 0.0f, startAngle, endAngle, true);
    g.setColour (kPanelEdge.withMultipliedAlpha (alpha));
    g.strokePath (track, PathStrokeType (lineW, PathStrokeType::curved, PathStrokeType::rounded));

    Path value;
    value.addCentredArc (centre.x, centre.y, arcR, arcR, 0.0f, startAngle, angle, true);
    g.setColour (kBronze.withMultipliedAlpha (alpha));
    g.strokePath (value, PathStrokeType (lineW, PathStrokeType::curved, PathStrokeType::rounded));

    const float knobR = arcR - lineW * 1.2f;
    g.setGradientFill (ColourGradient (Colour (0xff3a2e24), centre.x, centre.y - knobR,
                                       Colour (0xff1a1410), centre.x, centre.y + knobR, false));
    g.fillEllipse (Rectangle<float> (knobR * 2, knobR * 2).withCentre (centre));

    Path pointer;
    pointer.addRoundedRectangle (-1.5f, -knobR, 3.0f, knobR * 0.55f, 1.5f);
    g.setColour (kText.withMultipliedAlpha (alpha));
    g.fillPath (pointer, AffineTransform::rotation (angle).translated (centre));
}

void BardLookAndFeel::drawButtonBackground (Graphics& g, Button& b, const Colour& bg, bool over, bool down)
{
    auto r = b.getLocalBounds().toFloat().reduced (1.0f);
    Colour c = b.getToggleState() ? kBronze : bg;
    if (down) c = c.brighter (0.2f);
    else if (over) c = c.brighter (0.1f);
    g.setColour (c);
    g.fillRoundedRectangle (r, 5.0f);
    g.setColour (kBronze.withAlpha (0.6f));
    g.drawRoundedRectangle (r, 5.0f, 1.0f);
}

// ---------------------------------------------------------------------------
KnobWithLabel::KnobWithLabel (const String& c)
{
    slider.setSliderStyle (Slider::RotaryHorizontalVerticalDrag);
    slider.setTextBoxStyle (Slider::TextBoxBelow, false, 64, 16);
    addAndMakeVisible (slider);
    label.setText (c, dontSendNotification);
    label.setJustificationType (Justification::centred);
    label.setFont (FontOptions (12.0f, Font::bold));
    label.setColour (Label::textColourId, kTextDim);
    addAndMakeVisible (label);
}

void KnobWithLabel::attach (AudioProcessorValueTreeState& state, const String& paramId)
{
    attachment.reset();
    attachment = std::make_unique<AudioProcessorValueTreeState::SliderAttachment> (state, paramId, slider);
    slider.setNumDecimalPlacesToDisplay (2);
}

void KnobWithLabel::resized()
{
    auto r = getLocalBounds();
    label.setBounds (r.removeFromTop (16));
    slider.setBounds (r);
}

void Panel::paint (Graphics& g)
{
    auto r = getLocalBounds().toFloat().reduced (1.0f);
    g.setColour (kPanel);
    g.fillRoundedRectangle (r, 8.0f);
    g.setColour (kPanelEdge);
    g.drawRoundedRectangle (r, 8.0f, 1.2f);
    g.setColour (kBronze);
    g.setFont (FontOptions (14.0f, Font::bold));
    g.drawText (title, getLocalBounds().removeFromTop (28).withTrimmedLeft (14), Justification::centredLeft);
}

// ---------------------------------------------------------------------------
BardbarianEditor::BardbarianEditor (BardbarianProcessor& p)
    : AudioProcessorEditor (&p), proc (p), scoreView (p), dragChip (p)
{
    setLookAndFeel (&lnf);

    // ---- header ----
    for (int i = 0; i < proc.getNumPrograms(); ++i) presetBox.addItem (proc.getProgramName (i), i + 1);
    presetBox.setSelectedId (proc.getCurrentProgram() + 1, dontSendNotification);
    presetBox.onChange = [this] { proc.setCurrentProgram (presetBox.getSelectedId() - 1); };
    presetBox.setTooltip ("Sound presets for the hybrid synth (they do not change the composition)");
    addAndMakeVisible (presetBox);

    // ---- composer ----
    addAndMakeVisible (composerPanel);
    for (int s = 0; s < bard::NumStyles; ++s) styleBox.addItem (bard::styleName (s), s + 1);
    keyBox.addItem ("Style default", 1);
    for (int k = 0; k < 12; ++k) keyBox.addItem (String (bard::keyName (k)) + " minor", k + 2);
    for (int m = 0; m < bard::NumModes; ++m) modeBox.addItem (bard::modeName (m), m + 1);
    for (auto* b : { &styleBox, &keyBox, &modeBox }) { styleCombo (*b); addAndMakeVisible (b); }
    caption (styleLabel, "Style");
    caption (keyLabel, "Key");
    caption (modeLabel, "Mode");
    caption (tempoLabel, "Tempo");
    caption (lengthLabel, "Loop length");
    caption (intensityLabel, "Intensity");
    caption (seedLabel, "Seed");
    for (auto* l : { &styleLabel, &keyLabel, &modeLabel, &tempoLabel, &lengthLabel, &intensityLabel, &seedLabel })
        addAndMakeVisible (l);
    styleInfo.setFont (FontOptions (11.5f));
    styleInfo.setColour (Label::textColourId, kTextDim);
    styleInfo.setJustificationType (Justification::topLeft);
    addAndMakeVisible (styleInfo);

    tempoSlider.setRange (39.0, 200.0, 1.0);
    tempoSlider.textFromValueFunction = [] (double v) { return v < 40.0 ? String ("Style") : String ((int) v) + " BPM"; };
    tempoSlider.valueFromTextFunction = [] (const String& t) { return t.getDoubleValue() < 40.0 ? 39.0 : t.getDoubleValue(); };
    lengthSlider.setRange (30.0, 120.0, 5.0);
    lengthSlider.textFromValueFunction = [] (double v) { return String ((int) v / 60) + ":" + String ((int) v % 60).paddedLeft ('0', 2); };
    intensitySlider.setRange (0.0, 1.0, 0.01);
    intensitySlider.textFromValueFunction = [] (double v) { return String (roundToInt (v * 100)) + " %"; };
    for (auto* s : { &tempoSlider, &lengthSlider, &intensitySlider })
    {
        s->setSliderStyle (Slider::LinearHorizontal);
        s->setTextBoxStyle (Slider::TextBoxRight, false, 70, 20);
        s->onValueChange = [this] { pushSettings(); };
        addAndMakeVisible (s);
        s->updateText();
    }
    seedEditor.setInputRestrictions (7, "0123456789");
    seedEditor.setJustification (Justification::centredLeft);
    seedEditor.onReturnKey = [this] { pushSettings(); forge (false); };
    seedEditor.onFocusLost = [this] { pushSettings(); };
    addAndMakeVisible (seedEditor);
    for (auto* t : { &choirToggle, &percToggle, &accelToggle })
    {
        t->onClick = [this] { pushSettings(); };
        addAndMakeVisible (t);
    }
    accelToggle.setTooltip ("Tempo rises steadily over the loop (on by default for Wheel of Toil)");
    styleBox.onChange = [this] {
        if (updating) return;
        accelToggle.setToggleState (styleBox.getSelectedId() - 1 == bard::StyleWheel, dontSendNotification);
        pushSettings();
    };
    keyBox.onChange = modeBox.onChange = [this] { pushSettings(); };

    forgeButton.onClick = [this] { forge (false); };
    forgeButton.setColour (TextButton::buttonColourId, kBronze);
    forgeButton.setColour (TextButton::textColourOffId, kBg);
    forgeButton.setTooltip ("Compose a new loop from these settings (the same seed gives the same loop)");
    diceButton.onClick = [this] { forge (true); };
    addAndMakeVisible (forgeButton);
    addAndMakeVisible (diceButton);

    // ---- score + transport ----
    addAndMakeVisible (scoreView);
    summaryLabel.setFont (FontOptions (14.0f, Font::bold));
    summaryLabel.setColour (Label::textColourId, kText);
    summaryLabel.setJustificationType (Justification::centredLeft);
    addAndMakeVisible (summaryLabel);
    positionLabel.setColour (Label::textColourId, kTextDim);
    positionLabel.setJustificationType (Justification::centredRight);
    addAndMakeVisible (positionLabel);
    statusLabel.setColour (Label::textColourId, kTextDim);
    addAndMakeVisible (statusLabel);

    playButton.onClick = [this] { proc.startPreview(); };
    stopButton.onClick = [this] { proc.stopPreview(); };
    syncToggle.setToggleState (proc.isSyncToHost(), dontSendNotification);
    syncToggle.onClick = [this] { proc.setSyncToHost (syncToggle.getToggleState()); };
    syncToggle.setTooltip ("When the DAW plays, the loop follows its transport and tempo, starting at bar 1");
    midiButton.onClick = [this] { exportFile (0); };
    wavButton.onClick = [this] { exportFile (1); };
    mp3Button.onClick = [this] { exportFile (2); };
    for (auto* b : { &playButton, &stopButton, &midiButton, &wavButton, &mp3Button }) addAndMakeVisible (b);
    addAndMakeVisible (syncToggle);
    addAndMakeVisible (dragChip);

    // ---- synth ----
    addAndMakeVisible (synthPanel);
    for (int i = 0; i < bard::NumInstruments; ++i)
    {
        auto* b = instButtons.add (new TextButton (bard::instrumentShortName (i)));
        b->setClickingTogglesState (false);
        b->setColour (TextButton::buttonColourId, kPanel.brighter (0.08f));
        b->onClick = [this, i] { selectInstrument (i); };
        b->setTooltip (String (bard::instrumentName (i)) + " - MIDI channel " + String (i + 1));
        addAndMakeVisible (b);
    }
    static const char* captions[9] = { "Level", "Pan", "Brightness", "Attack", "Release", "Ensemble", "Drive", "Vibrato", "Tone" };
    for (int k = 0; k < 9; ++k) addAndMakeVisible (instKnobs.add (new KnobWithLabel (captions[k])));
    reverbSize = std::make_unique<KnobWithLabel> ("Hall Size");
    reverbMix = std::make_unique<KnobWithLabel> ("Reverb");
    master = std::make_unique<KnobWithLabel> ("Master");
    reverbSize->attach (proc.apvts, "reverb_size");
    reverbMix->attach (proc.apvts, "reverb_mix");
    master->attach (proc.apvts, "master");
    for (auto* k : { reverbSize.get(), reverbMix.get(), master.get() }) addAndMakeVisible (k);
    instInfo.setFont (FontOptions (12.0f));
    instInfo.setColour (Label::textColourId, kTextDim);
    addAndMakeVisible (instInfo);

    routingBox.addItem ("Multitimbral (ch 1-11)", 1);
    for (int i = 0; i < bard::NumInstruments; ++i) routingBox.addItem (String ("All channels -> ") + bard::instrumentName (i), i + 2);
    routingBox.setSelectedId (proc.getInputRouting() + 2, dontSendNotification);
    routingBox.onChange = [this] { proc.setInputRouting (routingBox.getSelectedId() - 2); };
    routingBox.setTooltip ("How incoming MIDI from the DAW is played. Use a single instrument when you drag one part onto its own track");
    caption (routingLabel, "MIDI input");
    addAndMakeVisible (routingBox);
    addAndMakeVisible (routingLabel);

    selectInstrument (0);
    pullSettings();
    proc.addChangeListener (this);
    changeListenerCallback (nullptr);

    setResizable (false, false);
    setSize (1200, 790);
    startTimerHz (30);
}

BardbarianEditor::~BardbarianEditor()
{
    proc.removeChangeListener (this);
    setLookAndFeel (nullptr);
}

void BardbarianEditor::pullSettings()
{
    const ScopedValueSetter<bool> svs (updating, true);
    const auto g = proc.getGenSettings();
    styleBox.setSelectedId (g.style + 1, dontSendNotification);
    keyBox.setSelectedId (g.key < 0 ? 1 : g.key + 2, dontSendNotification);
    modeBox.setSelectedId (g.mode + 1, dontSendNotification);
    tempoSlider.setValue (g.tempo <= 0 ? 39.0 : g.tempo, dontSendNotification);
    lengthSlider.setValue (g.lengthSeconds, dontSendNotification);
    intensitySlider.setValue (g.intensity, dontSendNotification);
    seedEditor.setText (String (g.seed), false);
    choirToggle.setToggleState (g.choir, dontSendNotification);
    percToggle.setToggleState (g.percussion, dontSendNotification);
    accelToggle.setToggleState (g.accelerando < 0 ? g.style == bard::StyleWheel : g.accelerando > 0, dontSendNotification);
    styleInfo.setText (bard::styleDescription (g.style), dontSendNotification);
}

void BardbarianEditor::pushSettings()
{
    if (updating) return;
    bard::GenSettings g = proc.getGenSettings();
    g.style = styleBox.getSelectedId() - 1;
    g.key = keyBox.getSelectedId() <= 1 ? -1 : keyBox.getSelectedId() - 2;
    g.mode = modeBox.getSelectedId() - 1;
    g.tempo = tempoSlider.getValue() < 40.0 ? 0.0 : tempoSlider.getValue();
    g.lengthSeconds = lengthSlider.getValue();
    g.intensity = (float) intensitySlider.getValue();
    g.seed = (uint32_t) jmax (1, seedEditor.getText().getIntValue());
    g.choir = choirToggle.getToggleState();
    g.percussion = percToggle.getToggleState();
    g.accelerando = accelToggle.getToggleState() ? 1 : 0;
    proc.setGenSettings (g);
    styleInfo.setText (bard::styleDescription (g.style), dontSendNotification);
}

void BardbarianEditor::forge (bool newSeed)
{
    pushSettings();
    if (newSeed) proc.generateWithNewSeed();
    else proc.generate();
    pullSettings();
}

void BardbarianEditor::changeListenerCallback (ChangeBroadcaster*)
{
    const auto r = proc.getCurrent();
    scoreView.setScore (r.score);
    summaryLabel.setText (r.summary, dontSendNotification);
    pullSettings();
}

void BardbarianEditor::selectInstrument (int i)
{
    selected = i;
    for (int b = 0; b < instButtons.size(); ++b)
    {
        instButtons[b]->setToggleState (b == i, dontSendNotification);
        instButtons[b]->setColour (TextButton::textColourOffId, b == i ? kBg : ScoreView::colourFor (b));
    }
    const bool modal = bard::isModalInstrument (i);
    for (int k = 0; k < 9; ++k)
    {
        instKnobs[k]->attach (proc.apvts, BardbarianProcessor::paramId (i, kSuffix[k]));
        bool enabled = true;
        if (modal && (k == 5 || k == 7)) enabled = false;            // ensemble, vibrato
        if (i == bard::Timpani && k == 6) enabled = false;           // drive
        instKnobs[k]->setEnabled (enabled);
    }
    instKnobs[2]->setCaption (modal ? "Mallet" : "Brightness");
    instKnobs[3]->setCaption (modal ? "Softness" : "Attack");
    instKnobs[4]->setCaption (modal ? "Ring" : "Release");
    instKnobs[8]->setCaption (modal ? "Tune" : "Tone");
    instInfo.setText (String (bard::instrumentName (i)) + "  (ch " + String (i + 1) + ")   " + kInstInfo[i], dontSendNotification);
}

void BardbarianEditor::exportFile (int kind)
{
    static const char* ext[] = { ".mid", ".wav", ".mp3" };
    static const char* pattern[] = { "*.mid", "*.wav", "*.mp3" };
    const File start = File::getSpecialLocation (File::userMusicDirectory).getChildFile (proc.suggestedName() + ext[kind]);
    chooser = std::make_unique<FileChooser> ("Save the loop", start, pattern[kind]);
    chooser->launchAsync (FileBrowserComponent::saveMode | FileBrowserComponent::canSelectFiles | FileBrowserComponent::warnAboutOverwriting,
                          [this, kind] (const FileChooser& fc) {
                              File f = fc.getResult();
                              if (f == File()) return;
                              f = f.withFileExtension (ext[kind]);
                              if (kind == 0)
                              {
                                  String err;
                                  statusLabel.setText (proc.exportMidi (f, -1, err) ? "Saved " + f.getFileName() : err, dontSendNotification);
                                  return;
                              }
                              SafePointer<BardbarianEditor> safe (this);
                              statusLabel.setText ("Rendering...", dontSendNotification);
                              proc.startAudioExport (f, kind == 2, [safe] (bool, String msg) {
                                  if (safe) safe->statusLabel.setText (msg, dontSendNotification);
                              });
                          });
}

void BardbarianEditor::timerCallback()
{
    scoreView.setPlayhead (proc.getPlayheadQuarters());
    const auto r = proc.getCurrent();
    const double total = r.score.lengthSeconds();
    auto fmt = [] (double s) { const int m = (int) (s / 60.0); return String (m) + ":" + String (s - m * 60.0, 1).paddedLeft ('0', 4); };
    const bool active = proc.getPlayheadQuarters() >= 0.0;
    positionLabel.setText ((proc.isFollowingHost() ? "DAW  " : active ? "Preview  " : "") + fmt (active ? proc.getPlayheadSeconds() : 0.0)
                               + " / " + fmt (total),
                           dontSendNotification);
    playButton.setToggleState (proc.isPreviewing(), dontSendNotification);
    if (proc.isExporting())
        statusLabel.setText ("Rendering... " + String (roundToInt (proc.getExportProgress() * 100.0f)) + " %", dontSendNotification);
    for (auto* b : { &wavButton, &mp3Button }) b->setEnabled (! proc.isExporting());
}

void BardbarianEditor::paint (Graphics& g)
{
    g.fillAll (kBg);
    auto header = getLocalBounds().removeFromTop (56);
    g.setGradientFill (ColourGradient (Colour (0xff2a2018), 0.0f, 0.0f, kBg, 0.0f, 56.0f, false));
    g.fillRect (header);
    g.setColour (kBronze);
    g.setFont (FontOptions (30.0f, Font::bold));
    g.drawText ("BARDBARIAN", header.withTrimmedLeft (16).withWidth (260), Justification::centredLeft);
    g.setColour (kTextDim);
    g.setFont (FontOptions (12.0f));
    g.drawText ("generative orchestral loops  |  hybrid synth  |  v" JucePlugin_VersionString, header.withTrimmedLeft (230).withWidth (360),
                Justification::centredLeft);
    g.setColour (kPanelEdge);
    g.drawHorizontalLine (56, 0.0f, (float) getWidth());
}

void BardbarianEditor::resized()
{
    presetBox.setBounds (getWidth() - 252, 14, 236, 28);

    // ---- composer column ----
    auto c = Rectangle<int> (12, 66, 300, 440);
    composerPanel.setBounds (c);
    auto in = c.reduced (14).withTrimmedTop (24);
    auto row = [&in] (int h) { auto r = in.removeFromTop (h); in.removeFromTop (6); return r; };
    auto labelled = [&] (Label& l, Component& comp, int h = 26) {
        auto r = row (h);
        l.setBounds (r.removeFromLeft (78));
        comp.setBounds (r);
    };
    labelled (styleLabel, styleBox);
    styleInfo.setBounds (row (34));
    labelled (keyLabel, keyBox);
    labelled (modeLabel, modeBox);
    labelled (tempoLabel, tempoSlider);
    labelled (lengthLabel, lengthSlider);
    labelled (intensityLabel, intensitySlider);
    labelled (seedLabel, seedEditor);
    {
        auto r = row (24);
        const int w = r.getWidth() / 3;
        choirToggle.setBounds (r.removeFromLeft (w - 14));
        percToggle.setBounds (r.removeFromLeft (w + 4));
        accelToggle.setBounds (r);
    }
    in.removeFromTop (4);
    forgeButton.setBounds (row (48));
    diceButton.setBounds (row (28));

    // ---- score + transport ----
    auto s = Rectangle<int> (324, 66, getWidth() - 336, 440);
    summaryLabel.setBounds (s.removeFromTop (24));
    auto bottom = s.removeFromBottom (36);
    s.removeFromBottom (6);
    auto transport = s.removeFromBottom (30);
    s.removeFromBottom (6);
    scoreView.setBounds (s);
    playButton.setBounds (transport.removeFromLeft (80));
    transport.removeFromLeft (6);
    stopButton.setBounds (transport.removeFromLeft (80));
    transport.removeFromLeft (12);
    syncToggle.setBounds (transport.removeFromLeft (200));
    positionLabel.setBounds (transport);
    midiButton.setBounds (bottom.removeFromLeft (118));
    bottom.removeFromLeft (6);
    wavButton.setBounds (bottom.removeFromLeft (118));
    bottom.removeFromLeft (6);
    mp3Button.setBounds (bottom.removeFromLeft (118));
    bottom.removeFromLeft (12);
    dragChip.setBounds (bottom.removeFromLeft (210));
    bottom.removeFromLeft (10);
    statusLabel.setBounds (bottom);

    // ---- synth ----
    auto y = Rectangle<int> (12, 516, getWidth() - 24, getHeight() - 528);
    synthPanel.setBounds (y);
    auto sp = y.reduced (14).withTrimmedTop (24);
    auto buttons = sp.removeFromTop (30);
    const int bw = buttons.getWidth() / bard::NumInstruments;
    for (auto* b : instButtons) b->setBounds (buttons.removeFromLeft (bw).reduced (2, 0));
    sp.removeFromTop (6);
    instInfo.setBounds (sp.removeFromTop (20));
    sp.removeFromTop (6);
    auto knobs = sp;
    auto right = knobs.removeFromRight (380);
    for (auto* k : instKnobs) k->setBounds (knobs.removeFromLeft (knobs.getWidth() / jmax (1, 9 - instKnobs.indexOf (k))).withHeight (110));
    auto globals = right.removeFromTop (110);
    const int gw = globals.getWidth() / 3;
    reverbSize->setBounds (globals.removeFromLeft (gw));
    reverbMix->setBounds (globals.removeFromLeft (gw));
    master->setBounds (globals);
    right.removeFromTop (10);
    routingLabel.setBounds (right.removeFromLeft (80).withHeight (26));
    routingBox.setBounds (right.withHeight (26));
}
