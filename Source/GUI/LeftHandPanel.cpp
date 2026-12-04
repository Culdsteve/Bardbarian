#include "LeftHandPanel.h"

namespace arp
{
LeftHandPanel::LeftHandPanel (BardbarianProcessor& p)
    : proc (p),
      onBtn (p.apvts, IDs::lhOn, "LEFT HAND ON"),
      chordBtn (p.apvts, IDs::lhChord, "PLAY AS CHORD"),
      density (p.apvts, IDs::lhDensity, "Density"),
      range (p.apvts, IDs::lhRange, "Range"),
      rest (p.apvts, IDs::lhRest, "Rest"),
      octave (p.apvts, IDs::lhOctave, "Octave"),
      level (p.apvts, IDs::lhLevel, "Level"),
      vst (p, LeftHand, true),
      templates (p)
{
    onBtn.setTooltip ("Left hand on / off (plays, records and exports with the right hand)");
    lhLock.setTooltip ("Lock the left hand: New, Dice and right-hand knob changes no longer regenerate it\n"
                       "(it still follows key, scale, tempo and length)");
    lhLock.setToggleState (proc.isLocked ("lh"), juce::dontSendNotification);
    lhLock.onClick = [this] { proc.setLocked ("lh", lhLock.getToggleState()); };
    lockLabel.setFont (juce::Font (juce::FontOptions (12.0f)));

    modeBox.addItem ("Arpeggio", 1);
    modeBox.addItem ("Motif", 2);
    modeBox.setTooltip ("Left hand mode");
    modeBox.onChange = [this]
    {
        if (syncing) return;
        proc.setGenMode (modeBox.getSelectedId() == 2 ? GenMode::Motif : GenMode::Arp, LeftHand);
        proc.setGenStyle (0, LeftHand);
        refreshStyles();
        proc.generateLeftHand (false);
    };
    styleBox.setTooltip ("Left hand style");
    styleBox.onChange = [this]
    {
        if (syncing || styleBox.getSelectedId() <= 0) return;
        proc.setGenStyle (styleBox.getSelectedId() - 1, LeftHand);
        proc.generateLeftHand (false);
    };

    juce::StringArray chordNames;
    for (auto& c : Theory::chordTypes()) chordNames.add (c.name);
    chordTypeBox.addItemList (chordNames, 1);
    chordTypeAtt = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment> (proc.apvts, IDs::lhChordType, chordTypeBox);
    chordBtn.setTooltip ("Left hand plays every note as the selected chord (from the transport or held keys)");

    density.slider.setTooltip ("How many notes the left hand plays");
    range.slider.setTooltip ("Left hand pitch range");
    rest.slider.setTooltip ("Random rests in the left hand (seeded: more rest removes more of the same notes)");
    octave.slider.setTooltip ("Left hand octave shift (default -1: below the right hand)");
    level.slider.setTooltip ("Left hand volume");

    newBtn.setTooltip ("Generate a new left hand that matches the right hand (key, scale, chords, length)");
    newBtn.onClick = [this] { proc.generateLeftHand (true); status ("New left hand for \"" + proc.getClip (RightHand).name + "\""); };
    editBtn.setTooltip ("Show the left hand in the sequencer for editing (RIGHT / LEFT switch in the toolbar)");
    editBtn.onClick = [this] { proc.setActiveHand (LeftHand); status ("Editing the left hand"); };

    presets = SynthPresets::all();
    juce::String lastCat;
    for (int i = 0; i < (int) presets.size(); ++i)
    {
        if (presets[(size_t) i].category != lastCat) { lastCat = presets[(size_t) i].category; presetBox.addSectionHeading (lastCat); }
        presetBox.addItem (presets[(size_t) i].name, i + 1);
    }
    presetBox.setTooltip ("Left hand built-in synth preset");
    presetBox.onChange = [this] { if (! syncing) loadPreset (presetBox.getSelectedId() - 1); };
    prevBtn.onClick = [this] { loadPreset (juce::jmax (0, presetBox.getSelectedId() - 2)); };
    nextBtn.onClick = [this] { loadPreset (juce::jmin ((int) presets.size() - 1, presetBox.getSelectedId())); };
    randomBtn.setTooltip ("Random left hand preset (pads, keys, strings, harps, drones)");
    randomBtn.onClick = [this] { proc.randomLeftPreset(); status ("Left hand preset: " + proc.leftPresetName); };
    vst.onStatus = [this] (const juce::String& s) { status (s); };
    templates.onStatus = [this] (const juce::String& s) { status (s); };

    for (auto* c : std::initializer_list<juce::Component*> {
             &onBtn, &chordBtn, &lhLock, &lockLabel, &modeBox, &styleBox, &chordTypeBox, &presetBox,
             &density, &range, &rest, &octave, &level, &newBtn, &editBtn, &prevBtn, &nextBtn, &randomBtn, &vst, &templates })
        addAndMakeVisible (c);

    proc.addChangeListener (this);
    changeListenerCallback (nullptr);
}

LeftHandPanel::~LeftHandPanel() { proc.removeChangeListener (this); }

void LeftHandPanel::refreshStyles()
{
    styleBox.clear (juce::dontSendNotification);
    styleBox.addItemList (Generator::stylesFor (proc.getGenMode (LeftHand)), 1);
    styleBox.setSelectedId (proc.getGenStyle (LeftHand) + 1, juce::dontSendNotification);
}

void LeftHandPanel::loadPreset (int i)
{
    if (i < 0 || i >= (int) presets.size()) return;
    proc.applyLeftPreset (presets[(size_t) i]);
    status ("Left hand preset: " + presets[(size_t) i].name + "  (" + presets[(size_t) i].category + ")");
}

void LeftHandPanel::changeListenerCallback (juce::ChangeBroadcaster*)
{
    syncing = true;
    modeBox.setSelectedId (proc.getGenMode (LeftHand) == GenMode::Motif ? 2 : 1, juce::dontSendNotification);
    refreshStyles();
    lhLock.setToggleState (proc.isLocked ("lh"), juce::dontSendNotification);
    bool found = false;
    for (int i = 0; i < (int) presets.size(); ++i)
        if (presets[(size_t) i].name == proc.leftPresetName) { presetBox.setSelectedId (i + 1, juce::dontSendNotification); found = true; break; }
    if (! found) presetBox.setText (proc.leftPresetName, juce::dontSendNotification);
    const bool hosted = proc.getHostedPlugin (LeftHand) != nullptr;
    for (auto* c : std::initializer_list<juce::Component*> { &presetBox, &prevBtn, &nextBtn, &randomBtn })
        c->setEnabled (! hosted);
    syncing = false;
}

void LeftHandPanel::paint (juce::Graphics& g)
{
    const auto* lf = dynamic_cast<FantasyLookAndFeel*> (&getLookAndFeel());
    const auto& t = lf ? lf->theme() : Themes::all().front();
    drawSection (g, genArea, "Left hand: generator (matches the right hand)", t);
    drawSection (g, soundArea, "Left hand: sound", t);
}

void LeftHandPanel::resized()
{
    auto r = getLocalBounds().reduced (6);
    genArea = r.removeFromLeft (r.getWidth() * 55 / 100);
    r.removeFromLeft (6);
    soundArea = r;

    {
        auto a = genArea.reduced (10, 6).withTrimmedTop (16);
        auto top = a.removeFromTop (30);
        onBtn.setBounds (top.removeFromLeft (130).reduced (2, 2));
        top.removeFromLeft (6);
        lhLock.setBounds (top.removeFromLeft (26).reduced (1, 3));
        lockLabel.setBounds (top.removeFromLeft (84));
        modeBox.setBounds (top.removeFromLeft (120).reduced (2, 2));
        styleBox.setBounds (top.removeFromLeft (190).reduced (2, 2));
        top.removeFromLeft (6);
        newBtn.setBounds (top.removeFromLeft (130).reduced (2, 1));
        editBtn.setBounds (top.removeFromLeft (130).reduced (2, 1));
        a.removeFromTop (6);
        auto chord = a.removeFromRight (190);
        chord.removeFromTop (14);
        chordBtn.setBounds (chord.removeFromTop (34).reduced (4, 2));
        chord.removeFromTop (8);
        chordTypeBox.setBounds (chord.removeFromTop (30).reduced (4, 2));
        for (auto* k : { &density, &range, &rest, &octave, &level })
            k->setBounds (a.removeFromLeft (92).reduced (3, 0));
    }
    {
        auto a = soundArea.reduced (10, 6).withTrimmedTop (16);
        auto row = a.removeFromTop (30);
        prevBtn.setBounds (row.removeFromLeft (28).reduced (1, 2));
        presetBox.setBounds (row.removeFromLeft (240).reduced (2, 2));
        nextBtn.setBounds (row.removeFromLeft (28).reduced (1, 2));
        randomBtn.setBounds (row.removeFromLeft (120).reduced (2, 2));
        templates.setBounds (row.reduced (2, 2));
        a.removeFromTop (6);
        vst.setBounds (a);
    }
}
} // namespace arp
