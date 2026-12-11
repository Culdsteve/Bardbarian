#include "PluginEditor.h"
#include "GUI/Widgets.h"
#include "GUI/PianoRoll.h"
#include "GUI/SynthPanel.h"
#include "GUI/FxPanel.h"
#include "GUI/PatternPanel.h"
#include "GUI/InstrumentPanel.h"
#include "Engine/ExtraModes.h"
#include "GUI/BatchPanel.h"
#include "Engine/NameGenerator.h"

using namespace arp;

//==============================================================================
class LevelMeter : public juce::Component
{
public:
    float level = 0;
    void paint (juce::Graphics& g) override
    {
        const auto* lf = dynamic_cast<FantasyLookAndFeel*> (&getLookAndFeel());
        const auto& t = lf ? lf->theme() : Themes::all().front();
        auto r = getLocalBounds().toFloat();
        g.setColour (t.panel2);
        g.fillRoundedRectangle (r, 3);
        const float db = juce::Decibels::gainToDecibels (level, -60.0f);
        const float frac = juce::jlimit (0.0f, 1.0f, (db + 60.0f) / 60.0f);
        auto fill = r.withTop (r.getBottom() - r.getHeight() * frac);
        g.setGradientFill (juce::ColourGradient (t.accent2, 0, r.getBottom(), level > 0.95f ? t.danger : t.accent, 0, r.getY(), false));
        g.fillRoundedRectangle (fill, 3);
    }
};

//==============================================================================
class MainView : public juce::Component, public juce::FileDragAndDropTarget, private juce::ChangeListener, private juce::Timer
{
public:
    MainView (BardbarianProcessor& p, BardbarianEditor& e)
        : proc (p), editor (e),
          density (p.apvts, IDs::density, "Density", true),
          range (p.apvts, IDs::range, "Range", true),
          speed (p.apvts, IDs::speed, "Speed", true),
          length (p.apvts, IDs::length, "Length", true),
          rest (p.apvts, IDs::rest, "Rest", true),
          loopEnd (p.apvts, IDs::loopEnd, "Loop End"),
          strumKnob (p.apvts, IDs::strum, "Strum"),
          strumVaryKnob (p.apvts, IDs::strumVary, "Vary"),
          octaveKnob (p.apvts, IDs::octave, "Octave"),
          restartBtn (p.apvts, IDs::restart, "RESTART ON RELEASE"),
          fxBtn (p.apvts, IDs::fx, "FX"),
          chordBtn (p.apvts, IDs::chord, "PLAY ARP AS CHORD"),
          hostSyncBtn (p.apvts, IDs::hostSync, "FOLLOW HOST"),
          roll (p),
          tabs (juce::TabbedButtonBar::TabsAtTop),
          keyboard (p.keyboardState, juce::MidiKeyboardComponent::horizontalKeyboard)
    {
        setWantsKeyboardFocus (true);

        // ---------------- top bar
        nameLabel.setFont (FantasyLookAndFeel::titleFont (30.0f));
        nameLabel.setJustificationType (juce::Justification::centred);
        nameLabel.setEditable (false, true, false);
        nameLabel.setTooltip ("Generated name (double-click to rename). Used as the file name for MIDI, MP3 and preset export.");
        nameLabel.onTextChange = [this]
        {
            auto c = proc.getClip();
            c.name = nameLabel.getText().trim();
            if (c.name.isNotEmpty()) proc.commitClip (c, true);
        };
        addAndMakeVisible (nameLabel);
        renameBtn.setTooltip ("Roll a new name that matches the mood");
        renameBtn.onClick = [this]
        {
            auto c = proc.getClip();
            c.name = NameGenerator::generate (c, rng);
            proc.commitClip (c, true);
        };

        undoBtn.onClick = [this] { proc.undo(); };
        redoBtn.onClick = [this] { proc.redo(); };

        presetsBtn.onClick = [this] { showPresetsMenu(); };
        templatesBtn.setTooltip ("Generator templates: save / load every current setting, including the locks (no notes)");
        templatesBtn.onClick = [this] { showTemplatesMenu(); };
        for (auto& t : Themes::all()) themeBox.addItem (t.name, themeBox.getNumItems() + 1);
        themeBox.setTooltip ("Colour theme");
        themeBox.onChange = [this] { editor.applyTheme (themeBox.getText()); };
        for (int z : { 50, 60, 70, 75, 80, 90, 100, 110, 125, 150, 175, 200 }) zoomBox.addItem (juce::String (z) + "%", z);
        zoomBox.setTooltip ("GUI scale");
        zoomBox.onChange = [this] { if (zoomBox.getSelectedId() > 0) editor.setScale ((float) zoomBox.getSelectedId() / 100.0f); };
        maxBtn.setTooltip ("Maximize / restore the window");
        maxBtn.onClick = [this] { editor.toggleMaximize(); };
        panicBtn.setTooltip ("MIDI panic: all notes off everywhere");
        panicBtn.onClick = [this] { proc.panic(); status ("Panic: all notes off"); };

        exportMidiBtn.setTooltip ("Export what you hear as MIDI (chords, strum, octave).\n"
                                  "Named \"Key Scale BPM - Name\"; export key / octave are set in the Batch tab.");
        exportMp3Btn.setTooltip ("Render and export MP3 (instrument, FX and Mixer)");
        exportWavBtn.setTooltip ("Render and export WAV (instrument, FX and Mixer)");
        exportMidiBtn.onClick = [this] { exportMidi(); };
        exportMp3Btn.onClick = [this] { exportAudio ("mp3"); };
        exportWavBtn.onClick = [this] { exportAudio ("wav"); };
        dragZone.makeFile = [this] { return proc.writeTempMidiForDrag(); };
        dragZone.setTooltip ("Drag the clip into your DAW as a MIDI file (with a second \"... Bass\" file when Bass is on)");

        // ---------------- generator row
        sagaBox.addItemList (Generator::sagaNames(), 1);
        sagaBox.setTooltip ("Music style: sets key, scale, metre, tempo, chords, the figure and the orchestral\n"
                            "preset, then forges a new arp / motif (locks are respected)");
        sagaBox.onChange = [this]
        {
            if (syncing || sagaBox.getSelectedId() <= 0) return;
            proc.setSaga (sagaBox.getSelectedId() - 1);
            syncFromProcessor();
            status (sagaBox.getText() + ": " + Generator::sagaDescription (sagaBox.getSelectedId() - 1));
        };
        sectionBox.addItemList (Generator::sectionNames(), 1);
        sectionBox.setTooltip ("Song section: the generated MIDI matches it.\n"
                               "Intro starts sparse over a pedal, Chorus is denser and louder with octave doublings,\n"
                               "Bridge moves the harmony to the relative major, Build-Up crescendos into a roll,\n"
                               "Ending broadens into a final tonic chord ... (lock it to keep it when rolling the dice)");
        sectionBox.onChange = [this]
        {
            if (syncing || sectionBox.getSelectedId() <= 0) return;
            proc.setSection (sectionBox.getSelectedId() - 1);
            status (Generator::sectionDescription (sectionBox.getSelectedId() - 1));
        };
        modeBox.addItemList (Generator::modeNames(), 1);
        modeBox.setTooltip ("Arpeggio: broken chords - Motif: short melodic shapes - Theme: a melody in a mood (the box below)\n"
                            "Groove: a rhythmic riff on the chord roots - Phrase: whole melodic sentences with cadences");
        modeBox.onChange = [this]
        {
            const auto m = genModeFromInt (modeBox.getSelectedId() - 1);
            proc.setGenMode (m);
            if (m == GenMode::Theme) proc.pickMood (0);
            else { proc.setGenStyle (0); proc.generateNew (false); }
            refreshStyles();
            status (Generator::modeNames()[(int) m] + ": " + styleBox.getText() + describeStyle());
        };
        styleBox.onChange = [this]
        {
            if (styleBox.getSelectedId() <= 0) return;
            if (proc.getGenMode() == GenMode::Theme) proc.pickMood (styleBox.getSelectedId() - 1);
            else
            {
                proc.setGenStyle (styleBox.getSelectedId() - 1);
                proc.generateNew (false);
            }
            status (styleBox.getText() + describeStyle() + "  -  \"" + proc.getClip().name + "\"");
        };
        newBtn.setTooltip ("Generate a brand-new arp/motif with the current settings");
        newBtn.onClick = [this] { proc.generateNew (true); status ("Generated \"" + proc.getClip().name + "\""); };
        variationBtn.setTooltip ("Random variation of the current clip");
        variationBtn.onClick = [this] { proc.makeVariation(); status ("Variation: \"" + proc.getClip().name + "\""); };
        dice.onClick = [this]
        {
            proc.rollDice();
            syncFromProcessor();
            const auto vst = proc.getDiceHostedPreset();
            status ("The dice have spoken: \"" + proc.getClip().name + "\""
                    + (vst.isNotEmpty() ? "  -  VST3 preset: " + vst : juce::String()));
        };

        juce::StringArray chordNames;
        for (auto& c : Theory::chordTypes()) chordNames.add (c.name);
        chordTypeBox.addItemList (chordNames, 1);
        chordTypeAtt = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment> (proc.apvts, IDs::chordType, chordTypeBox);
        chordBtn.setTooltip ("ON: hold one key and every sequencer note becomes the selected chord, transposed to your key.\n"
                             "OFF: held keys play the arp/motif at the key(s) you hold.\n"
                             "Hold several keys: the shape you hold is applied to every note. Release to stop.");
        restartBtn.setTooltip ("Restart on release: when you let go of every key, the arp/motif goes back to its start.\n"
                               "Off: it pauses where it was and continues on the next key press.");
        {
            juce::StringArray names;
            for (auto& n : ArpPlayer::strumTypeNames()) names.add ("Strum: " + n);
            strumTypeBox.addItemList (names, 1);
            strumTypeAtt = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment> (proc.apvts, IDs::strumType, strumTypeBox);
            strumTypeBox.setTooltip ("Strum type: how notes that start together (chords) are spread in time.\n"
                                     "Down, Up, alternating, random, inside-out, harp glide, lazy drag, swell, rake, flam...");
            strumKnob.slider.setTooltip ("Strum time: total spread of one strum, 0 ms (block chord) to 2 s (slow harp roll)");
            strumVaryKnob.slider.setTooltip ("Strum variation: randomises strum time, note timing and velocity for a human feel");
            octaveKnob.slider.setTooltip ("Octave shift for everything the arp plays (-3 to +3)");
        }
        loopBtn.setRadioGroupId (77);
        singleBtn.setRadioGroupId (77);
        loopBtn.setClickingTogglesState (true);
        singleBtn.setClickingTogglesState (true);
        loopBtn.onClick = [this] { setParam (IDs::loop, 1.0f); };
        singleBtn.onClick = [this] { setParam (IDs::loop, 0.0f); };
        loopBtn.setTooltip ("Loop: plays the arp/motif over and over");
        singleBtn.setTooltip ("Single: one play-through");
        hostSyncBtn.setTooltip ("In a DAW: follow host tempo and transport");

        // ---------------- toolbar
        playBtn.setClickingTogglesState (true);
        playBtn.onClick = [this] { proc.setPlaying (playBtn.getToggleState()); };
        stopBtn.onClick = [this]
        {
            const bool wasStopped = ! proc.playing.load() && ! proc.recording.load();
            proc.stopPressed();
            playBtn.setToggleState (false, juce::dontSendNotification);
            status (wasStopped ? "Back to the beginning" : "Stopped (press Stop again to return to the beginning)");
        };
        stopBtn.setTooltip ("Stop: pauses at the playhead. Press again to go back to the beginning.");
        playBtn.setTooltip ("Play from the playhead (click anywhere in the sequencer to move it) - Space");
        recBtn.setClickingTogglesState (true);
        recBtn.setTooltip ("Record everything you hear: your keyboard, the arp/motif, chord-mode chords and strums");
        recBtn.onClick = [this] { proc.setRecording (recBtn.getToggleState()); status (recBtn.getToggleState() ? "Recording..." : "Recording finished"); };
        soundBtn.attach (proc.apvts, IDs::sound);
        soundBtn.setTooltip ("Sound: instruments on/off (turn off to use MIDI out only)");
        fxBtn.setTooltip ("Effects on/off");
        drumsBtn.setClickingTogglesState (true);
        drumsBtn.setTooltip ("Drums: adds battle drums and battle percussion (gran cassa, toms, tenor drum, snares, cymbal,\n"
                             "tam-tam, anvils) that match the saga, the song section and the melody. Played on the built-in\n"
                             "percussion (MIDI channel 10), exported as a separate \"... Drums.mid\" file.");
        drumsBtn.onClick = [this]
        {
            proc.setDrumsOn (drumsBtn.getToggleState());
            status (drumsBtn.getToggleState() ? "Battle drums added (" + juce::String ((int) proc.getClip().drums.size()) + " hits)" : "Drums removed");
        };
        bassBtn.setClickingTogglesState (true);
        bassBtn.getProperties().set ("bass", true);
        bassBtn.setTooltip ("Bass: adds a bass line that follows the chord progression and the rhythm of the sequence.\n"
                            "Drawn in its own colour. While on, every new clip gets a matching bass. MIDI export writes\n"
                            "a second file with \"Bass\" after the name.");
        bassBtn.onClick = [this]
        {
            proc.setBassOn (bassBtn.getToggleState());
            roll.zoomToFit();
            status (bassBtn.getToggleState() ? "Bass added (" + juce::String ((int) proc.getClip().bass.size()) + " notes)" : "Bass removed");
        };

        auto transform = [this] (juce::TextButton& b, const juce::String& tip, std::function<void (Clip&)> fn)
        {
            b.setTooltip (tip);
            b.onClick = [this, fn] { proc.applyTransform (fn); };   // the selected bar only, or all
        };
        transform (quantizeBtn, "Quantize selected (or all) notes to the grid", [this] (Clip& c) { Transforms::quantize (c, roll.getSnap()); });
        transform (humanizeBtn, "Humanize timing, length and velocity", [this] (Clip& c) { Transforms::humanize (c, rng, 0.7f); });
        transform (lengthsBtn, "Randomly make notes shorter or longer", [this] (Clip& c) { Transforms::randomLengths (c, rng); });
        transform (slideBtn, "Slide notes dramatically left/right at random", [this] (Clip& c) { Transforms::slideRandom (c, rng); });
        inversionBtn.setTooltip ("Inversion: every bar plays bar 1's figure on its own chord, each in a random inversion\n"
                                 "(root position, 1st or 2nd; neighbouring bars always differ). Click again for new ones.\n"
                                 "With a bar selected, only that bar (bar 1 selected: bar 1 gets a 1st or 2nd inversion).");
        inversionBtn.onClick = [this]
        {
            const auto inv = proc.makeInversions();
            if (inv.empty()) { status ("Inversion: bar 1 has no notes to invert"); return; }
            juce::StringArray parts;
            for (size_t b = 0; b < inv.size(); ++b)
                if (inv[b] >= 0) parts.add ("bar " + juce::String ((int) b + 1) + " " + Transforms::inversionName (inv[b]));
            status ("Inversions: " + parts.joinIntoString (", "));
        };
        transform (scatterBtn, "Move notes up/down at random, staying in scale", [this] (Clip& c) { Transforms::scatterPitch (c, rng); });
        leftBtn.onClick  = [this] { applyMove ([] (Clip& c) { Transforms::moveTime (c, -1); }); };
        rightBtn.onClick = [this] { applyMove ([] (Clip& c) { Transforms::moveTime (c, 1); }); };
        upBtn.onClick    = [this] { applyMove ([] (Clip& c) { Transforms::moveScale (c, 1); }); };
        downBtn.onClick  = [this] { applyMove ([] (Clip& c) { Transforms::moveScale (c, -1); }); };

        for (auto* b : std::initializer_list<juce::Button*> { &toolSelect, &toolDraw, &toolPaint, &toolErase })
        {
            b->setRadioGroupId (88);
            b->setClickingTogglesState (true);
        }
        toolSelect.setToggleState (true, juce::dontSendNotification);
        selectAllBtn.setTooltip ("Select all notes");
        selectNoneBtn.setTooltip ("Select none (cancel the selection)");
        toolSelect.setTooltip ("Select / move / resize (1). Drag empty space for a marquee. Double-click to add/remove.");
        toolDraw.setTooltip ("Draw notes with length (2)");
        toolPaint.setTooltip ("Paint single grid notes by dragging (3)");
        toolErase.setTooltip ("Erase notes (4). Right-click erases with any tool.");
        toolSelect.onClick = [this] { roll.setTool (PianoRoll::Tool::Select); };
        toolDraw.onClick   = [this] { roll.setTool (PianoRoll::Tool::Draw); };
        toolPaint.onClick  = [this] { roll.setTool (PianoRoll::Tool::Paint); };
        toolErase.onClick  = [this] { roll.setTool (PianoRoll::Tool::Erase); };
        selectAllBtn.onClick = [this] { proc.applyTransform ([] (Clip& c) { Transforms::selectAll (c, true); }); };
        selectNoneBtn.onClick = [this] { auto c = proc.getClip(); Transforms::selectAll (c, false); proc.commitClip (c); };
        deleteBtn.onClick = [this] { auto c = proc.getClip(); Transforms::deleteSelected (c); proc.commitClip (c); };
        dupBtn.onClick = [this] { auto c = proc.getClip(); Transforms::duplicateSelected (c); proc.commitClip (c); };
        clearAllBtn.getProperties().set ("danger", true);
        clearAllBtn.setTooltip ("Clear: delete every note in the sequencer (undoable)");
        deleteBtn.setTooltip ("Delete the selected notes");
        octUpBtn.onClick = [this] { applyMove ([] (Clip& c) { Transforms::transposeOctave (c, 1); }); };
        octDownBtn.onClick = [this] { applyMove ([] (Clip& c) { Transforms::transposeOctave (c, -1); }); };
        clearAllBtn.onClick = [this]
        {
            proc.clearAll();
            status (proc.getSelectedBar() >= 0 ? "Cleared bar " + juce::String (proc.getSelectedBar() + 1) + " (Undo brings it back)"
                                               : juce::String ("Cleared all notes (Undo brings them back)"));
        };
        barBtn.setTooltip ("Bar select: pick one bar. While a bar is selected, the dice, knobs and buttons change only that bar.\n"
                           "Double-click a bar number in the sequencer's bar ruler to select it too.");
        barBtn.onClick = [this] { showBarMenu(); };
        roll.onBarSelect = [this] (int bar)
        {
            proc.setSelectedBar (bar == proc.getSelectedBar() ? -1 : bar);
            status (proc.getSelectedBar() >= 0 ? "Bar " + juce::String (proc.getSelectedBar() + 1) + " selected: only this bar changes"
                                               : juce::String ("All bars"));
        };
        importBtn.setTooltip ("Import a MIDI file into the sequencer (or drag a .mid file onto the window)");
        importBtn.onClick = [this] { importMidiDialog(); };
        recLoopBtn.setClickingTogglesState (true);
        recLoopBtn.setToggleState (proc.recLoop, juce::dontSendNotification);
        recLoopBtn.setTooltip ("Loop recording: notes land at their position in the looping clip");
        recLoopBtn.onClick = [this] { proc.recLoop = recLoopBtn.getToggleState(); };
        overdubBtn.setClickingTogglesState (true);
        overdubBtn.setToggleState (proc.recOverdub, juce::dontSendNotification);
        overdubBtn.setTooltip ("Overdub: add the recording to the existing notes instead of replacing them");
        overdubBtn.onClick = [this] { proc.recOverdub = overdubBtn.getToggleState(); };
        const std::pair<const char*, double> snaps[] = { { "1/4", 1.0 }, { "1/8", 0.5 }, { "1/16", 0.25 }, { "1/32", 0.125 }, { "1/8 T", 1.0 / 3.0 }, { "1/16 T", 1.0 / 6.0 }, { "Off", 0.0 } };
        for (int i = 0; i < 7; ++i) { snapBox.addItem (snaps[i].first, i + 1); snapValues[(size_t) i] = snaps[i].second; }
        snapBox.setSelectedId (3, juce::dontSendNotification);
        snapBox.setTooltip ("Grid / snap");
        snapBox.onChange = [this]
        {
            const double v = snapValues[(size_t) juce::jlimit (0, 6, snapBox.getSelectedId() - 1)];
            roll.setSnap (v);
            if (v > 0) { auto c = proc.getClip(); c.grid = v; proc.updateClipNoUndo (c); }
        };
        fitBtn.onClick = [this] { roll.zoomToFit(); };
        fitBtn.setTooltip ("Zoom to fit (Ctrl+wheel zooms, Shift+wheel scrolls, Alt+wheel edits velocity)");

        // ---------------- info strip (note, key, scale, sig, bpm, progression)
        noteInfo.setFont (juce::Font (juce::FontOptions (14.0f, juce::Font::bold)));
        keyBox.addItemList (Theory::keyNames(), 1);
        for (int i = 0; i < (int) Theory::scales().size(); ++i) scaleBox.addItem (Theory::scales()[(size_t) i].name, i + 1);
        for (int i = 0; i < (int) Theory::timeSigs().size(); ++i) sigBox.addItem (Theory::timeSigName (Theory::timeSigs()[(size_t) i]), i + 1);
        progBox.setEditableText (true);
        progBox.addItemList (Theory::progressionPresets(), 1);
        progBox.setTooltip ("Chord progression in roman numerals (e.g. i VI III VII). Click a chord in the lane above the notes to edit one bar.");
        {
            const auto names = Transforms::noteLengthNames();
            for (int i = 0; i < names.size(); ++i) noteLenBox.addItem (i == 0 ? juce::String ("Length: Free") : "Length: " + names[i], i + 1);
        }
        noteLenBox.setTooltip ("Note length: sets every note in the sequencer (and the bass) to this length.\n"
                               "Free keeps the generated lengths. Legato holds each note until the next one.");
        noteLenBox.onChange = [this]
        {
            if (syncing || noteLenBox.getSelectedId() <= 0) return;
            proc.setNoteLength (noteLenBox.getSelectedId() - 1);
            status (noteLenBox.getSelectedId() == 1 ? "Note length: Free (generated lengths)" : "All notes set to " + noteLenBox.getText().fromFirstOccurrenceOf (": ", false, false));
        };
        bpmSlider.setSliderStyle (juce::Slider::IncDecButtons);
        bpmSlider.setRange (30, 240, 1);
        bpmSlider.setTextBoxStyle (juce::Slider::TextBoxLeft, false, 46, 24);
        keyBox.onChange = [this] { if (! syncing) { auto c = proc.getClip(); Transforms::conformTo (c, keyBox.getSelectedId() - 1, c.scaleIndex); proc.commitClip (c, true); } };
        scaleBox.onChange = [this] { if (! syncing) { auto c = proc.getClip(); Transforms::conformTo (c, c.key, scaleBox.getSelectedId() - 1); proc.commitClip (c, true); } };
        sigBox.onChange = [this]
        {
            if (syncing) return;
            auto c = proc.getClip();
            c.sig = Theory::timeSigs()[(size_t) juce::jmax (0, sigBox.getSelectedId() - 1)];
            proc.updateClipNoUndo (c);
            proc.regenerateFromKnobs();
        };
        bpmSlider.onValueChange = [this] { if (! syncing) { auto c = proc.getClip(); c.bpm = bpmSlider.getValue(); proc.commitClip (c, true); } };
        progBox.onChange = [this]
        {
            if (syncing) return;
            auto c = proc.getClip();
            c.progression = Theory::parseProgression (progBox.getText());
            proc.updateClipNoUndo (c);
            proc.regenerateFromKnobs();
        };
        recQuantize.setClickingTogglesState (true);
        recQuantize.setToggleState (proc.snapRecording, juce::dontSendNotification);
        recQuantize.setTooltip ("Quantize recordings to the grid (MIDI is quantized by default)");
        recQuantize.onClick = [this] { proc.snapRecording = recQuantize.getToggleState(); };
        statusLabel.setJustificationType (juce::Justification::centredRight);
        statusLabel.setFont (juce::Font (juce::FontOptions (13.0f, juce::Font::italic)));

        roll.onHover = [this] (const juce::String& s) { noteInfo.setText (s.isEmpty() ? "Note: -" : "Note: " + s, juce::dontSendNotification); };
        roll.onChordLaneEdit = [this] (int bar, int degree)
        {
            auto c = proc.getClip();
            std::vector<int> prog;
            for (int b = 0; b < c.numBars(); ++b) prog.push_back (c.degreeAtBeat (b * c.beatsPerBar() + 0.001));
            if (bar < (int) prog.size()) prog[(size_t) bar] = degree;
            c.progression = prog;
            proc.updateClipNoUndo (c);
            proc.regenerateFromKnobs();
        };

        // ---------------- lock wiring
        auto bindLock = [this] (LockButton& l, const juce::String& key)
        {
            l.setToggleState (proc.isLocked (key), juce::dontSendNotification);
            l.onClick = [this, &l, key] { proc.setLocked (key, l.getToggleState()); };
        };
        bindLock (density.lock, "density");
        bindLock (range.lock, "range");
        bindLock (speed.lock, "speed");
        bindLock (length.lock, "length");
        bindLock (rest.lock, "rest");
        rest.slider.setTooltip ("Rest: removes notes at random to leave space (seeded, so more rest removes more of the same notes)");
        loopEnd.slider.setTooltip ("Loop End: deletes notes in the last part of the very last bar (default 1/4 bar)\n"
                                   "so delay, echo and reverb can ring out before the loop starts again");
        bindLock (sagaLock, "saga");
        sagaLock.setTooltip ("Lock the music style from the dice");
        bindLock (sectionLock, "section");
        sectionLock.setTooltip ("Lock the song section from the dice");
        bindLock (modeLock, "mode");
        bindLock (styleLock, "style");
        bindLock (chordLock, "chordType");
        bindLock (keyLock, "key");
        bindLock (scaleLock, "scale");
        bindLock (sigLock, "sig");
        bindLock (bpmLock, "bpm");
        bindLock (progLock, "progression");
        bindLock (noteLenLock, "noteLength");
        noteLenLock.setTooltip ("Lock the note length from the dice");
        bindLock (instLock, "instrument");
        instLock.setTooltip ("Lock the instrument preset from the dice");

        // ---------------- tabs
        auto* synthPanel = new SynthPanel (proc);
        auto* fxPanel = new FxPanel (proc);
        auto* patternPanel = new PatternPanel (proc);
        auto* instPanel = new InstrumentPanel (proc);
        auto* mixerPanel = new MixerPanel (proc);
        auto* batchPanel = new BatchPanel (proc);
        synthPanel->onStatus = fxPanel->onStatus = patternPanel->onStatus = instPanel->onStatus = mixerPanel->onStatus
            = batchPanel->onStatus = [this] (const juce::String& s) { status (s); };
        tabs.addTab ("Synth", juce::Colours::transparentBlack, synthPanel, true);
        tabs.addTab ("FX", juce::Colours::transparentBlack, fxPanel, true);
        tabs.addTab ("Mixer", juce::Colours::transparentBlack, mixerPanel, true);
        tabs.addTab ("Patterns", juce::Colours::transparentBlack, patternPanel, true);
        tabs.addTab ("Instrument (VST3)", juce::Colours::transparentBlack, instPanel, true);
        tabs.addTab ("Batch", juce::Colours::transparentBlack, batchPanel, true);
        tabs.setTabBarDepth (30);
        tabs.setOutline (0);

        keyboard.setAvailableRange (24, 108);
        keyboard.setKeyWidth (16.0f);
        keyboard.setLowestVisibleKey (36);
        keyboard.setWantsKeyboardFocus (false);

        for (auto* c : std::initializer_list<juce::Component*> {
                 &renameBtn, &undoBtn, &redoBtn, &presetsBtn, &templatesBtn, &themeBox, &zoomBox, &maxBtn, &panicBtn,
                 &exportMidiBtn, &dragZone, &exportMp3Btn, &exportWavBtn,
                 &sagaBox, &sagaLock, &sectionBox, &sectionLock, &modeBox, &modeLock, &styleBox, &styleLock, &density, &range, &speed, &length, &rest, &loopEnd, &dice, &newBtn, &variationBtn,
                 &chordBtn, &chordTypeBox, &chordLock, &loopBtn, &singleBtn, &hostSyncBtn, &instLock, &meter,
                 &restartBtn, &strumTypeBox, &strumKnob, &strumVaryKnob, &octaveKnob, &clearAllBtn, &importBtn, &recLoopBtn, &overdubBtn,
                 &playBtn, &stopBtn, &recBtn, &soundBtn, &fxBtn, &bassBtn, &drumsBtn, &quantizeBtn, &humanizeBtn, &lengthsBtn, &slideBtn, &scatterBtn, &inversionBtn,
                 &leftBtn, &rightBtn, &upBtn, &downBtn, &toolSelect, &toolDraw, &toolPaint, &toolErase,
                 &selectAllBtn, &selectNoneBtn, &deleteBtn, &dupBtn, &barBtn, &snapBox, &fitBtn, &octUpBtn, &octDownBtn,
                 &noteInfo, &keyBox, &keyLock, &scaleBox, &scaleLock, &sigBox, &sigLock, &bpmSlider, &bpmLock, &progBox, &progLock, &noteLenBox, &noteLenLock,
                 &recQuantize, &roll, &tabs, &statusLabel, &keyboard })
            addAndMakeVisible (c);

        proc.addChangeListener (this);
        syncFromProcessor();
        startTimerHz (30);
    }

    ~MainView() override
    {
        proc.removeChangeListener (this);
    }

    void firstLayoutDone() { roll.zoomToFit(); }
    void selectTab (int i) { tabs.setCurrentTabIndex (juce::jlimit (0, tabs.getNumTabs() - 1, i)); }

    void paint (juce::Graphics& g) override
    {
        const auto& t = editor.getLnf().theme();
        g.fillAll (t.bg);
        // subtle starfield / vignette
        juce::Random r (1234);
        for (int i = 0; i < 90; ++i)
        {
            g.setColour (t.accent2.withAlpha (0.05f + r.nextFloat() * 0.12f));
            const float s = 1.0f + r.nextFloat() * 1.8f;
            g.fillEllipse (r.nextFloat() * getWidth(), r.nextFloat() * 70.0f, s, s);
        }
        drawSection (g, genArea, "Generator", t);
        drawSection (g, chordArea, "Performance", t);
        drawSection (g, toolArea, {}, t);

        // logo
        g.setFont (FantasyLookAndFeel::titleFont (26.0f));
        g.setGradientFill (juce::ColourGradient (t.accent2, (float) logoArea.getX(), 0, t.accent, (float) logoArea.getRight(), 0, false));
        g.drawText ("Bardbarian", logoArea, juce::Justification::centredLeft);
        g.setColour (t.textDim);
        g.setFont (juce::Font (juce::FontOptions (11.0f)));
        g.drawText ("epic barbarian arps & motifs", logoArea.translated (2, 20), juce::Justification::centredLeft);

        // name plate
        g.setColour (t.panel.withAlpha (0.85f));
        g.fillRoundedRectangle (nameLabel.getBounds().toFloat().expanded (4, 0), 10.0f);
        g.setColour (t.accent.withAlpha (0.6f));
        g.drawRoundedRectangle (nameLabel.getBounds().toFloat().expanded (4, 0), 10.0f, 1.3f);
    }

    void resized() override
    {
        auto r = getLocalBounds().reduced (8);

        // ---------------- top bar
        auto top = r.removeFromTop (54);
        logoArea = top.removeFromLeft (220);
        auto right = top.removeFromRight (600);
        panicBtn.setBounds (right.removeFromRight (48).reduced (3, 8));
        maxBtn.setBounds (right.removeFromRight (48).reduced (3, 8));
        zoomBox.setBounds (right.removeFromRight (74).reduced (3, 12));
        themeBox.setBounds (right.removeFromRight (140).reduced (3, 12));
        presetsBtn.setBounds (right.removeFromRight (84).reduced (3, 10));
        templatesBtn.setBounds (right.removeFromRight (96).reduced (3, 10));
        right.removeFromRight (6);
        redoBtn.setBounds (right.removeFromRight (44).reduced (2, 7));
        undoBtn.setBounds (right.removeFromRight (44).reduced (2, 7));
        top.removeFromRight (8);
        renameBtn.setBounds (top.removeFromRight (70).reduced (2, 12));
        nameLabel.setBounds (top.reduced (10, 4));
        r.removeFromTop (6);

        // ---------------- generator + performance row
        auto row = r.removeFromTop (124);
        chordArea = row.removeFromRight (540);
        row.removeFromRight (6);
        genArea = row;
        {
            auto a = genArea.reduced (10, 6).withTrimmedTop (14);
            auto combos = a.removeFromLeft (190).withTrimmedTop (-4);
            const int ch = combos.getHeight() / 4;
            auto c0 = combos.removeFromTop (ch);
            auto c1 = combos.removeFromTop (ch);
            auto c2 = combos.removeFromTop (ch);
            sagaLock.setBounds (c0.removeFromRight (22).reduced (0, 4));
            sagaBox.setBounds (c0.reduced (2, 1));
            sectionLock.setBounds (c1.removeFromRight (22).reduced (0, 4));
            sectionBox.setBounds (c1.reduced (2, 1));
            modeLock.setBounds (c2.removeFromRight (22).reduced (0, 4));
            modeBox.setBounds (c2.reduced (2, 1));
            styleLock.setBounds (combos.removeFromRight (22).reduced (0, 4));
            styleBox.setBounds (combos.reduced (2, 1));
            a.removeFromLeft (8);
            for (auto* k : { &density, &range, &rest, &speed, &length, &loopEnd })
                k->setBounds (a.removeFromLeft (76).reduced (2, 0));
            a.removeFromLeft (8);
            dice.setBounds (a.removeFromLeft (96));
            a.removeFromLeft (8);
            auto btns = a.removeFromLeft (130);
            newBtn.setBounds (btns.removeFromTop (btns.getHeight() / 2).reduced (2, 5));
            variationBtn.setBounds (btns.reduced (2, 5));
            a.removeFromLeft (10);
            auto inst = a.removeFromLeft (juce::jmax (100, a.getWidth() - 22));
            instLock.setBounds (inst.removeFromTop (24).removeFromLeft (24));
            instLabelArea = inst;
            meter.setBounds (a.removeFromRight (14).reduced (0, 6));
        }
        {
            auto a = chordArea.reduced (10, 6).withTrimmedTop (14);
            auto knobs = a.removeFromRight (234);
            for (auto* k : { &strumKnob, &strumVaryKnob, &octaveKnob })
                k->setBounds (knobs.removeFromLeft (78).reduced (2, 0));
            a.removeFromRight (6);
            const int rh = a.getHeight() / 3;
            auto r1 = a.removeFromTop (rh);
            chordBtn.setBounds (r1.removeFromLeft (r1.getWidth() / 2).reduced (2, 3));
            restartBtn.setBounds (r1.reduced (2, 3));
            auto r2 = a.removeFromTop (rh);
            strumTypeBox.setBounds (r2.removeFromRight (r2.getWidth() / 2).reduced (2, 4));
            chordLock.setBounds (r2.removeFromRight (22).reduced (0, 7));
            chordTypeBox.setBounds (r2.reduced (2, 4));
            auto r3 = a;
            hostSyncBtn.setBounds (r3.removeFromRight (r3.getWidth() * 2 / 5).reduced (2, 3));
            loopBtn.setBounds (r3.removeFromLeft (r3.getWidth() / 2).reduced (2, 3));
            singleBtn.setBounds (r3.reduced (2, 3));
        }
        r.removeFromTop (6);

        // ---------------- toolbar
        toolArea = r.removeFromTop (44);
        {
            auto a = toolArea.reduced (6, 6);
            auto put = [&a] (juce::Component& c, int w) { c.setBounds (a.removeFromLeft (w).reduced (2, 0)); };
            auto gap = [&a] (int w) { a.removeFromLeft (w); };
            put (playBtn, 42); put (stopBtn, 42); put (recBtn, 42); gap (6);
            put (soundBtn, 42); put (fxBtn, 42); put (bassBtn, 56); put (drumsBtn, 64); gap (10);
            put (quantizeBtn, 74); put (humanizeBtn, 80); put (lengthsBtn, 66); put (slideBtn, 52); put (scatterBtn, 64); put (inversionBtn, 72); gap (4);
            put (leftBtn, 32); put (rightBtn, 32); put (upBtn, 32); put (downBtn, 32); gap (4);
            put (octUpBtn, 34); put (octDownBtn, 34); gap (4);
            put (toolDraw, 38); put (toolPaint, 38); put (toolErase, 38); gap (6);
            put (toolSelect, 38); put (selectAllBtn, 38); put (selectNoneBtn, 38); gap (6);
            put (deleteBtn, 38); put (dupBtn, 76); put (clearAllBtn, 58); gap (6);
            put (barBtn, 74); gap (4);
            put (snapBox, 74); put (fitBtn, 42);
        }
        r.removeFromTop (4);

        // ---------------- info strip
        {
            auto a = r.removeFromTop (30);
            noteInfo.setBounds (a.removeFromLeft (120));
            auto put = [&a] (juce::Component& c, int w) { c.setBounds (a.removeFromLeft (w).reduced (2, 2)); };
            put (keyBox, 62); put (keyLock, 22);
            put (scaleBox, 150); put (scaleLock, 22);
            a.removeFromLeft (4);
            put (sigBox, 96); put (sigLock, 22);
            put (bpmSlider, 118); put (bpmLock, 22);
            put (progBox, 150); put (progLock, 22);
            put (noteLenBox, 112); put (noteLenLock, 22);
            a.removeFromLeft (6);
            put (recQuantize, 100); put (recLoopBtn, 80); put (overdubBtn, 78);
            a.removeFromLeft (6);
            exportWavBtn.setBounds (a.removeFromRight (56).reduced (2, 1));
            exportMp3Btn.setBounds (a.removeFromRight (56).reduced (2, 1));
            exportMidiBtn.setBounds (a.removeFromRight (56).reduced (2, 1));
            dragZone.setBounds (a.removeFromRight (100).reduced (2, 0));
            importBtn.setBounds (a.removeFromRight (juce::jmin (96, a.getWidth())).reduced (2, 1));
        }
        r.removeFromTop (4);

        // ---------------- bottom: keyboard + tabs, rest is the piano roll
        keyboard.setBounds (r.removeFromBottom (54));
        keyboard.setKeyWidth ((float) keyboard.getWidth() / 50.0f);
        r.removeFromBottom (4);
        tabs.setBounds (r.removeFromBottom (242));
        statusLabel.setBounds (tabs.getBounds().removeFromTop (30).withTrimmedLeft (480).reduced (6, 2));
        r.removeFromBottom (4);
        roll.setBounds (r);
    }

    void status (const juce::String& s) { statusLabel.setText (s, juce::dontSendNotification); }

    void syncFromProcessor()
    {
        syncing = true;
        const auto& c = proc.getClip();
        nameLabel.setText (c.name, juce::dontSendNotification);
        sagaBox.setSelectedId (c.saga + 1, juce::dontSendNotification);
        sagaLock.setToggleState (proc.isLocked ("saga"), juce::dontSendNotification);
        sectionBox.setSelectedId (proc.getSection() + 1, juce::dontSendNotification);
        sectionLock.setToggleState (proc.isLocked ("section"), juce::dontSendNotification);
        modeBox.setSelectedId ((int) proc.getGenMode() + 1, juce::dontSendNotification);
        refreshStyles();
        keyBox.setSelectedId (c.key + 1, juce::dontSendNotification);
        scaleBox.setSelectedId (c.scaleIndex + 1, juce::dontSendNotification);
        int sigIdx = 0;
        for (int i = 0; i < (int) Theory::timeSigs().size(); ++i)
            if (Theory::timeSigs()[(size_t) i] == c.sig) sigIdx = i;
        sigBox.setSelectedId (sigIdx + 1, juce::dontSendNotification);
        bpmSlider.setValue (c.bpm, juce::dontSendNotification);
        progBox.setText (Theory::progressionToText (c.progression, c.scale()), juce::dontSendNotification);
        noteLenBox.setSelectedId (proc.getNoteLength() + 1, juce::dontSendNotification);
        barBtn.setButtonText (proc.getSelectedBar() >= 0 ? "Bar " + juce::String (proc.getSelectedBar() + 1) : juce::String ("Bar: All"));
        barBtn.setToggleState (proc.getSelectedBar() >= 0, juce::dontSendNotification);
        bassBtn.setToggleState (proc.isBassOn(), juce::dontSendNotification);
        drumsBtn.setToggleState (proc.isDrumsOn(), juce::dontSendNotification);
        drumsBtn.setColour (juce::TextButton::buttonOnColourId, Themes::drumsColour (editor.getLnf().theme()));
        bassBtn.setColour (juce::TextButton::buttonOnColourId, Themes::bassColour (editor.getLnf().theme()));
        undoBtn.setEnabled (proc.canUndo());
        redoBtn.setEnabled (proc.canRedo());
        recBtn.setToggleState (proc.recording.load(), juce::dontSendNotification);
        recLoopBtn.setToggleState (proc.recLoop, juce::dontSendNotification);
        overdubBtn.setToggleState (proc.recOverdub, juce::dontSendNotification);
        const bool loop = proc.apvts.getRawParameterValue (IDs::loop)->load() > 0.5f;
        loopBtn.setToggleState (loop, juce::dontSendNotification);
        singleBtn.setToggleState (! loop, juce::dontSendNotification);
        themeBox.setText (proc.themeName, juce::dontSendNotification);
        {
            const int z = (int) std::round (proc.uiScale * 100.0f);
            zoomBox.setSelectedId (z, juce::dontSendNotification);
            if (zoomBox.getSelectedId() != z) zoomBox.setText (juce::String (z) + "%", juce::dontSendNotification);
        }
        for (auto* l : { &modeLock, &styleLock, &chordLock, &keyLock, &scaleLock, &sigLock, &bpmLock, &progLock, &instLock })
            juce::ignoreUnused (l);
        density.lock.setToggleState (proc.isLocked ("density"), juce::dontSendNotification);
        range.lock.setToggleState (proc.isLocked ("range"), juce::dontSendNotification);
        speed.lock.setToggleState (proc.isLocked ("speed"), juce::dontSendNotification);
        length.lock.setToggleState (proc.isLocked ("length"), juce::dontSendNotification);
        rest.lock.setToggleState (proc.isLocked ("rest"), juce::dontSendNotification);
        modeLock.setToggleState (proc.isLocked ("mode"), juce::dontSendNotification);
        styleLock.setToggleState (proc.isLocked ("style"), juce::dontSendNotification);
        chordLock.setToggleState (proc.isLocked ("chordType"), juce::dontSendNotification);
        keyLock.setToggleState (proc.isLocked ("key"), juce::dontSendNotification);
        scaleLock.setToggleState (proc.isLocked ("scale"), juce::dontSendNotification);
        sigLock.setToggleState (proc.isLocked ("sig"), juce::dontSendNotification);
        bpmLock.setToggleState (proc.isLocked ("bpm"), juce::dontSendNotification);
        progLock.setToggleState (proc.isLocked ("progression"), juce::dontSendNotification);
        noteLenLock.setToggleState (proc.isLocked ("noteLength"), juce::dontSendNotification);
        instLock.setToggleState (proc.isLocked ("instrument"), juce::dontSendNotification);
        syncing = false;

        const bool lengthChanged = std::abs (c.lengthBeats - lastLength) > 1.0e-6;
        lastLength = c.lengthBeats;
        roll.refreshFromProcessor();
        if (lengthChanged) roll.zoomToFit();
        repaint (instLabelArea);
    }

    bool keyPressed (const juce::KeyPress& k) override
    {
        if (k == juce::KeyPress ('z', juce::ModifierKeys::commandModifier, 0)) { proc.undo(); return true; }
        if (k == juce::KeyPress ('y', juce::ModifierKeys::commandModifier, 0)
            || k == juce::KeyPress ('z', juce::ModifierKeys::commandModifier | juce::ModifierKeys::shiftModifier, 0)) { proc.redo(); return true; }
        if (k == juce::KeyPress (juce::KeyPress::spaceKey))
        {
            playBtn.setToggleState (! playBtn.getToggleState(), juce::sendNotification);
            return true;
        }
        return false;
    }

    void paintOverChildren (juce::Graphics& g) override
    {
        const auto& t = editor.getLnf().theme();
        auto a = instLabelArea;
        g.setColour (t.textDim);
        g.setFont (juce::Font (juce::FontOptions (11.0f, juce::Font::bold)));
        g.drawText ("INSTRUMENT", a.removeFromTop (16).translated (0, -22).withTrimmedLeft (28), juce::Justification::centredLeft);
        g.setColour (t.text);
        g.setFont (juce::Font (juce::FontOptions (14.0f, juce::Font::bold)));
        const auto* h = proc.getHostedPlugin();
        g.drawFittedText (h != nullptr ? "VST3 " + h->getName() : proc.currentPresetName, a.removeFromTop (36), juce::Justification::topLeft, 2);
        g.setColour (t.accent2);
        g.setFont (juce::Font (juce::FontOptions (12.0f)));
        g.drawFittedText (Generator::sectionNames()[proc.getSection()] + " section", a.removeFromTop (32), juce::Justification::topLeft, 2);
    }

private:
    BardbarianProcessor& proc;
    BardbarianEditor& editor;
    juce::Random rng;
    bool syncing = false;
    double lastLength = -1;
    juce::Rectangle<int> logoArea, genArea, chordArea, toolArea, instLabelArea;

    juce::Label nameLabel;
    juce::TextButton renameBtn { "Rename" }, presetsBtn { "Presets" }, templatesBtn { "Templates" };
    juce::TextButton bassBtn { "Bass" }, drumsBtn { "Drums" }, barBtn { "Bar: All" };
    juce::ComboBox noteLenBox;
    LockButton noteLenLock;
    IconButton maxBtn { IconButton::Square, "Maximize" }, panicBtn { IconButton::Skull, "Panic", true };
    UndoRedoButton undoBtn { false, "Undo (Ctrl+Z)" }, redoBtn { true, "Redo (Ctrl+Y)" };
    juce::ComboBox themeBox, zoomBox;
    juce::TextButton exportMidiBtn { "MIDI" }, exportMp3Btn { "MP3" }, exportWavBtn { "WAV" };
    MidiDragZone dragZone;

    juce::ComboBox sagaBox, sectionBox, modeBox, styleBox, chordTypeBox;
    LockButton sagaLock, sectionLock, modeLock, styleLock, chordLock, instLock;
    LabeledKnob density, range, speed, length, rest, loopEnd, strumKnob, strumVaryKnob, octaveKnob;
    ParamToggle restartBtn;
    juce::ComboBox strumTypeBox;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment> strumTypeAtt;
    juce::TextButton clearAllBtn { "Clear" }, importBtn { "Import MIDI" }, recLoopBtn { "LOOP REC" }, overdubBtn { "OVERDUB" };
    DiceButton dice;
    juce::TextButton newBtn { "Forge Arp / Motif" }, variationBtn { "Variation" };
    ParamToggle fxBtn, chordBtn, hostSyncBtn;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment> chordTypeAtt;
    juce::TextButton loopBtn { "LOOP" }, singleBtn { "SINGLE" };
    LevelMeter meter;

    IconButton playBtn { IconButton::Play, "Play" }, stopBtn { IconButton::Stop, "Stop" }, recBtn { IconButton::Record, "Record" },
               soundBtn { IconButton::Speaker, "Sound" };
    IconButton octUpBtn { IconButton::FatUp, "Transpose octave up (selected notes, or all)" },
               octDownBtn { IconButton::FatDown, "Transpose octave down (selected notes, or all)" };
    juce::TextButton quantizeBtn { "Quantize" }, humanizeBtn { "Humanize" }, lengthsBtn { "Lengths" }, slideBtn { "Slide" }, scatterBtn { "Scatter" }, inversionBtn { "Inversion" };
    ArrowButton leftBtn { ArrowButton::Left, "Move notes left one grid step" }, rightBtn { ArrowButton::Right, "Move notes right one grid step" },
                upBtn { ArrowButton::Up, "Move notes up one scale step" }, downBtn { ArrowButton::Down, "Move notes down one scale step" };
    IconButton toolSelect { IconButton::Pointer, "Select" };
    IconButton toolDraw { IconButton::Pencil, "Draw" }, toolPaint { IconButton::Brush, "Paint" }, toolErase { IconButton::Eraser, "Erase" };
    IconButton selectAllBtn { IconButton::SelectAll, "Select All" }, selectNoneBtn { IconButton::Cancel, "Select None" };
    juce::TextButton dupBtn { "Duplicate" }, fitBtn { "Fit" };
    IconButton deleteBtn { IconButton::Trash, "Delete" };
    juce::ComboBox snapBox;
    std::array<double, 7> snapValues {};

    juce::Label noteInfo { {}, "Note: -" }, statusLabel;
    juce::ComboBox keyBox, scaleBox, sigBox, progBox;
    juce::Slider bpmSlider;
    LockButton keyLock, scaleLock, sigLock, bpmLock, progLock;
    juce::TextButton recQuantize { "Rec Quantize" };

    PianoRoll roll;
    juce::TabbedComponent tabs;
    juce::MidiKeyboardComponent keyboard;
    std::unique_ptr<juce::FileChooser> chooser;

    void setParam (const juce::String& id, float v)
    {
        if (auto* p = proc.apvts.getParameter (id)) p->setValueNotifyingHost (p->convertTo0to1 (v));
    }

    void refreshStyles()
    {
        styleBox.clear (juce::dontSendNotification);
        styleBox.addItemList (Generator::stylesFor (proc.getGenMode()), 1);
        styleBox.setSelectedId (proc.getGenStyle() + 1, juce::dontSendNotification);
        const auto d = ExtraModes::describe (proc.getGenMode(), proc.getGenStyle());
        styleBox.setTooltip (proc.getGenMode() == GenMode::Theme
                                 ? "Mood: " + d + "\nPicking a mood also sets its scale, tempo and progression (unless locked)"
                                 : d.isNotEmpty() ? d : juce::String ("Style of the arpeggio / motif"));
    }

    juce::String describeStyle() const
    {
        const auto d = ExtraModes::describe (proc.getGenMode(), proc.getGenStyle());
        if (d.isEmpty()) return {};
        if (proc.getGenMode() != GenMode::Theme) return " - " + d;
        const auto& c = proc.getClip();
        return " - " + d + " (" + Theory::scales()[(size_t) c.scaleIndex].name + ", " + juce::String ((int) c.bpm) + " BPM)";
    }

    void applyMove (std::function<void (Clip&)> fn) { proc.applyTransform (fn); }   // the selected bar only, or all

    void changeListenerCallback (juce::ChangeBroadcaster*) override { syncFromProcessor(); }

    void timerCallback() override
    {
        roll.tick();
        meter.level = proc.getOutputLevel();
        meter.repaint();
        if (playBtn.getToggleState() != proc.playing.load()) playBtn.setToggleState (proc.playing.load(), juce::dontSendNotification);
        if (recBtn.getToggleState() != proc.recording.load()) recBtn.setToggleState (proc.recording.load(), juce::dontSendNotification);
    }

    juce::File exportFolder() const { return ClipIO::userSubDir ("Exports"); }

    static bool isMidiFile (const juce::String& path)
    {
        return path.endsWithIgnoreCase (".mid") || path.endsWithIgnoreCase (".midi");
    }

    bool isInterestedInFileDrag (const juce::StringArray& files) override
    {
        for (auto& f : files) if (isMidiFile (f)) return true;
        return false;
    }

    void filesDropped (const juce::StringArray& files, int, int) override
    {
        for (auto& f : files)
            if (isMidiFile (f)) { importMidiFile (juce::File (f)); return; }
    }

    void importMidiFile (const juce::File& f)
    {
        juce::String err;
        if (proc.importMidi (f, err)) { status ("Imported " + f.getFileName() + " (Undo to revert)"); roll.zoomToFit(); }
        else status (err);
    }

    void importMidiDialog()
    {
        chooser = std::make_unique<juce::FileChooser> ("Import MIDI", exportFolder(), "*.mid;*.midi");
        chooser->launchAsync (juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles,
            [this] (const juce::FileChooser& fc)
            {
                auto f = fc.getResult();
                if (f.existsAsFile()) importMidiFile (f);
            });
    }

    void exportMidi()
    {
        auto def = exportFolder().getChildFile (ClipIO::safeFileName (proc.exportBaseName()) + ".mid");
        if (! proc.getClip().bass.empty()) ClipIO::bassFileFor (def).deleteFile();
        chooser = std::make_unique<juce::FileChooser> ("Export MIDI", def, "*.mid");
        chooser->launchAsync (juce::FileBrowserComponent::saveMode | juce::FileBrowserComponent::warnAboutOverwriting,
            [this] (const juce::FileChooser& fc)
            {
                auto f = fc.getResult();
                if (f == juce::File()) return;
                f = f.withFileExtension ("mid");
                const bool ok = proc.exportMidi (f);
                const auto bf = ClipIO::bassFileFor (f);
                status (! ok ? juce::String ("MIDI export failed")
                             : "Exported " + f.getFileName() + (proc.getClip().bass.empty() ? juce::String() : " + " + bf.getFileName()));
            });
    }

    void exportAudio (const juce::String& ext)
    {
        auto def = exportFolder().getChildFile (ClipIO::safeFileName (proc.exportBaseName()) + "." + ext);
        chooser = std::make_unique<juce::FileChooser> ("Export audio", def, "*." + ext);
        chooser->launchAsync (juce::FileBrowserComponent::saveMode | juce::FileBrowserComponent::warnAboutOverwriting,
            [this, ext] (const juce::FileChooser& fc)
            {
                auto f = fc.getResult();
                if (f == juce::File()) return;
                f = f.withFileExtension (ext);
                status ("Rendering " + f.getFileName() + "...");
                const bool loop = proc.apvts.getRawParameterValue (IDs::loop)->load() > 0.5f;
                const bool ok = proc.exportAudio (f, loop ? 2 : 1, 5.0);
                status (ok ? "Exported " + f.getFileName() : "Audio export failed");
            });
    }

    void showBarMenu()
    {
        juce::PopupMenu m;
        const int sel = proc.getSelectedBar();
        const auto& c = proc.getClip();
        m.addItem (1, "All bars", true, sel < 0);
        m.addSeparator();
        for (int b = 0; b < c.numBars(); ++b)
            m.addItem (100 + b, "Bar " + juce::String (b + 1) + "  (" + Theory::diatonicChordName (c.key, c.scale(), c.degreeAtBeat (b * c.beatsPerBar() + 0.001)) + ")",
                       true, sel == b);
        m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (&barBtn), [this] (int r)
        {
            if (r == 0) return;
            proc.setSelectedBar (r == 1 ? -1 : r - 100);
            status (proc.getSelectedBar() >= 0 ? "Bar " + juce::String (proc.getSelectedBar() + 1) + " selected: dice, knobs and buttons change only this bar"
                                               : juce::String ("All bars"));
        });
    }

    void showTemplatesMenu()
    {
        const auto dir = BardbarianProcessor::generatorTemplateDir();
        const auto ext = BardbarianProcessor::generatorTemplateExt();
        juce::PopupMenu m;
        m.addItem (1, "Save generator template...");
        m.addItem (2, "Load template file...");
        m.addItem (3, "Open template folder");
        juce::PopupMenu list;
        auto files = dir.findChildFiles (juce::File::findFiles, false, "*" + ext);
        files.sort();
        for (int i = 0; i < files.size(); ++i) list.addItem (100 + i, files[i].getFileNameWithoutExtension());
        m.addSeparator();
        m.addSubMenu ("Load template", list, files.size() > 0);
        auto loaded = [this] (const juce::File& f)
        {
            if (proc.loadGeneratorTemplate (f)) { syncFromProcessor(); status ("Loaded template " + f.getFileNameWithoutExtension() + " (Undo restores the clip)"); }
            else status ("Could not load " + f.getFileName());
        };
        m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (&templatesBtn), [this, files, dir, ext, loaded] (int r)
        {
            if (r == 1)
            {
                chooser = std::make_unique<juce::FileChooser> ("Save generator template",
                    dir.getChildFile (ClipIO::safeFileName (proc.getClip().name) + " Template" + ext), "*" + ext);
                chooser->launchAsync (juce::FileBrowserComponent::saveMode | juce::FileBrowserComponent::warnAboutOverwriting,
                    [this, ext] (const juce::FileChooser& fc)
                    {
                        auto f = fc.getResult();
                        if (f == juce::File()) return;
                        f = f.withFileExtension (ext);
                        status (proc.saveGeneratorTemplate (f) ? "Saved template " + f.getFileNameWithoutExtension() + " (settings + locks)"
                                                               : juce::String ("Template save failed"));
                    });
            }
            else if (r == 2)
            {
                chooser = std::make_unique<juce::FileChooser> ("Load generator template", dir, "*" + ext);
                chooser->launchAsync (juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles,
                    [loaded] (const juce::FileChooser& fc) { auto f = fc.getResult(); if (f.existsAsFile()) loaded (f); });
            }
            else if (r == 3) dir.revealToUser();
            else if (r >= 100 && r - 100 < files.size()) loaded (files[r - 100]);
        });
    }

    void showPresetsMenu()
    {
        juce::PopupMenu m;
        m.addItem (1, "Save preset as \"" + proc.getClip().name + "\"");
        m.addItem (2, "Save preset as...");
        m.addItem (3, "Load preset file...");
        m.addItem (4, "Open preset folder");
        juce::PopupMenu list;
        auto files = BardbarianProcessor::presetDir().findChildFiles (juce::File::findFiles, false, "*.arpv");
        files.sort();
        for (int i = 0; i < files.size(); ++i) list.addItem (100 + i, files[i].getFileNameWithoutExtension());
        m.addSeparator();
        m.addSubMenu ("Load saved preset", list, files.size() > 0);
        m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (&presetsBtn), [this, files] (int r)
        {
            if (r == 1)
            {
                auto f = BardbarianProcessor::presetDir().getChildFile (ClipIO::safeFileName (proc.getClip().name) + ".arpv");
                status (proc.savePreset (f) ? "Saved preset " + f.getFileName() : "Preset save failed");
            }
            else if (r == 2)
            {
                chooser = std::make_unique<juce::FileChooser> ("Save preset",
                    BardbarianProcessor::presetDir().getChildFile (ClipIO::safeFileName (proc.getClip().name) + ".arpv"), "*.arpv");
                chooser->launchAsync (juce::FileBrowserComponent::saveMode | juce::FileBrowserComponent::warnAboutOverwriting,
                    [this] (const juce::FileChooser& fc)
                    {
                        auto f = fc.getResult();
                        if (f != juce::File()) status (proc.savePreset (f.withFileExtension ("arpv")) ? "Saved preset" : "Preset save failed");
                    });
            }
            else if (r == 3)
            {
                chooser = std::make_unique<juce::FileChooser> ("Load preset", BardbarianProcessor::presetDir(), "*.arpv");
                chooser->launchAsync (juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles,
                    [this] (const juce::FileChooser& fc)
                    {
                        auto f = fc.getResult();
                        if (f.existsAsFile()) { proc.loadPreset (f); editor.applyTheme (proc.themeName); status ("Loaded preset " + f.getFileName()); }
                    });
            }
            else if (r == 4) BardbarianProcessor::presetDir().revealToUser();
            else if (r >= 100 && r - 100 < files.size())
            {
                proc.loadPreset (files[r - 100]);
                editor.applyTheme (proc.themeName);
                status ("Loaded preset " + files[r - 100].getFileNameWithoutExtension());
            }
        });
    }
};

//==============================================================================
BardbarianEditor::BardbarianEditor (BardbarianProcessor& p) : AudioProcessorEditor (p), proc (p)
{
    lnf.setTheme (Themes::byName (proc.themeName));
    setLookAndFeel (&lnf);
    view = std::make_unique<MainView> (proc, *this);
    view->setBounds (0, 0, baseW, baseH);
    addAndMakeVisible (*view);

    setResizable (true, true);
    setResizeLimits (baseW / 3, baseH / 3, baseW * 3, baseH * 3);
    getConstrainer()->setFixedAspectRatio ((double) baseW / (double) baseH);

    float s = proc.uiScale;
    if (auto* d = juce::Desktop::getInstance().getDisplays().getPrimaryDisplay())
    {
        const auto area = d->userArea;
        if (area.getWidth() > 400 && area.getHeight() > 300)
            s = juce::jmin (s, (float) (area.getWidth() - 40) / baseW, (float) (area.getHeight() - 80) / baseH);
    }
    s = juce::jlimit (0.4f, 3.0f, s);
    setSize ((int) (baseW * s), (int) (baseH * s));
    view->firstLayoutDone();

    // Developer hook used to produce the README screenshots: BARD_SNAPSHOT=out.png [BARD_THEME=name] [BARD_TAB=n] [BARD_BASS=1] [BARD_DRUMS=1] [BARD_BAR=n] [BARD_MOOD=n]
    const auto snap = juce::SystemStats::getEnvironmentVariable ("BARD_SNAPSHOT", {});
    if (snap.isNotEmpty())
    {
        const auto themeEnv = juce::SystemStats::getEnvironmentVariable ("BARD_THEME", {});
        if (themeEnv.isNotEmpty()) applyTheme (themeEnv);
        view->selectTab (juce::SystemStats::getEnvironmentVariable ("BARD_TAB", "0").getIntValue());
        if (juce::SystemStats::getEnvironmentVariable ("BARD_BASS", {}).isNotEmpty()) { proc.setBassOn (true); view->firstLayoutDone(); }
        if (juce::SystemStats::getEnvironmentVariable ("BARD_DRUMS", {}).isNotEmpty()) { proc.setDrumsOn (true); view->firstLayoutDone(); }
        const int moodEnv = juce::SystemStats::getEnvironmentVariable ("BARD_MOOD", "0").getIntValue();   // 1 = first mood
        if (moodEnv > 0) { proc.pickMood (moodEnv - 1); view->syncFromProcessor(); }
        const int barEnv = juce::SystemStats::getEnvironmentVariable ("BARD_BAR", "0").getIntValue();
        if (barEnv > 0) { proc.setSelectedBar (barEnv - 1); proc.rollDice(); }
        juce::Timer::callAfterDelay (2500, [this, snap]
        {
            proc.uiScale = 1.0f;          // the view is captured at 100 %
            view->syncFromProcessor();
            auto img = view->createComponentSnapshot (view->getLocalBounds(), true, 1.0f);
            juce::File f (snap);
            f.deleteFile();
            juce::FileOutputStream os (f);
            juce::PNGImageFormat png;
            png.writeImageToStream (img, os);
            os.flush();
            juce::JUCEApplicationBase::quit();
        });
    }
}

BardbarianEditor::~BardbarianEditor()
{
    view.reset();
    setLookAndFeel (nullptr);
}

void BardbarianEditor::paint (juce::Graphics& g) { g.fillAll (lnf.theme().bg); }

void BardbarianEditor::resized()
{
    // Uniform scale; if a host/window forces a different aspect, centre the view.
    const float s = juce::jmin ((float) getWidth() / (float) baseW, (float) getHeight() / (float) baseH);
    const float ox = ((float) getWidth() - baseW * s) * 0.5f;
    const float oy = ((float) getHeight() - baseH * s) * 0.5f;
    view->setTransform (juce::AffineTransform::scale (s).translated (ox, oy));
    proc.uiScale = s;
}

void BardbarianEditor::setScale (float s)
{
    s = juce::jlimit (0.3f, 3.0f, s);
    setSize ((int) std::round (baseW * s), (int) std::round (baseH * s));
}

void BardbarianEditor::applyTheme (const juce::String& name)
{
    lnf.setTheme (Themes::byName (name));
    proc.themeName = lnf.theme().name;
    sendLookAndFeelChange();
    if (view != nullptr) view->syncFromProcessor();
    repaint();
}

void BardbarianEditor::toggleMaximize()
{
    // Standalone: maximize the host window; plugin: grow the editor to the display.
    if (auto* dw = findParentComponentOfClass<juce::DocumentWindow>())
        if (proc.wrapperType == juce::AudioProcessor::wrapperType_Standalone)
        {
            dw->setFullScreen (! dw->isFullScreen());
            return;
        }

    if (! maximized)
    {
        restoreScale = (float) getWidth() / baseW;
        auto* d = juce::Desktop::getInstance().getDisplays().getDisplayForRect (getScreenBounds());
        if (d == nullptr) return;
        const auto area = d->userArea;
        setScale (juce::jmin ((float) (area.getWidth() - 20) / baseW, (float) (area.getHeight() - 60) / baseH));
        maximized = true;
    }
    else
    {
        setScale (restoreScale);
        maximized = false;
    }
}
