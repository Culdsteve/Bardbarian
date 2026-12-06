#include "PatternPanel.h"

namespace arp
{
static const Theme& th (juce::Component& c)
{
    if (auto* lf = dynamic_cast<FantasyLookAndFeel*> (&c.getLookAndFeel())) return lf->theme();
    return Themes::all().front();
}

void PatternPanel::LibModel::paintListBoxItem (int row, juce::Graphics& g, int w, int h, bool sel)
{
    if (row < 0 || row >= (int) o.proc.library.size()) return;
    const auto& t = th (o);
    const auto& c = o.proc.library[(size_t) row];
    if (sel) { g.setColour (t.accent.withAlpha (0.55f)); g.fillRoundedRectangle (1, 1, (float) w - 2, (float) h - 2, 4); }
    g.setColour (t.text);
    g.setFont (juce::Font (juce::FontOptions (14.0f, juce::Font::bold)));
    g.drawText (juce::String (row + 1) + ".  " + c.name, 8, 0, w - 210, h, juce::Justification::centredLeft);
    g.setColour (t.textDim);
    g.setFont (juce::Font (juce::FontOptions (12.0f)));
    g.drawText (Theory::keyNames()[c.key] + " " + c.scale().name + "  " + juce::String ((int) c.bpm) + " bpm  "
                + juce::String (c.numBars()) + " bars", w - 210, 0, 205, h, juce::Justification::centredRight);
}

void PatternPanel::LibModel::listBoxItemDoubleClicked (int row, const juce::MouseEvent&)
{
    if (row >= 0 && row < (int) o.proc.library.size()) o.proc.commitClip (o.proc.library[(size_t) row]);
}

void PatternPanel::ChainModel::paintListBoxItem (int row, juce::Graphics& g, int w, int h, bool sel)
{
    if (row < 0 || row >= (int) o.proc.chain.size()) return;
    const auto& t = th (o);
    const auto& e = o.proc.chain[(size_t) row];
    if (sel) { g.setColour (t.accent.withAlpha (0.55f)); g.fillRoundedRectangle (1, 1, (float) w - 2, (float) h - 2, 4); }
    if (row == o.playingRow)
    {
        g.setColour (t.accent2.withAlpha (0.45f));
        g.fillRoundedRectangle (1, 1, (float) w - 2, (float) h - 2, 4);
    }
    juce::String name = (e.clipIndex >= 0 && e.clipIndex < (int) o.proc.library.size()) ? o.proc.library[(size_t) e.clipIndex].name : "(missing clip)";
    g.setColour (t.text);
    g.setFont (juce::Font (juce::FontOptions (14.0f, row == 0 ? juce::Font::bold : juce::Font::plain)));
    g.drawText (juce::String (row + 1) + ".  " + name + (row == 0 ? "   [master key/scale/bpm]" : ""), 8, 0, w - 60, h, juce::Justification::centredLeft);
    g.setColour (t.accent2);
    g.drawText ("x" + juce::String (e.repeats), w - 55, 0, 50, h, juce::Justification::centredRight);
}

PatternPanel::PatternPanel (BardbarianProcessor& p) : proc (p)
{
    for (auto* l : { &libList, &chainList })
    {
        l->setRowHeight (24);
        l->setMultipleSelectionEnabled (true);
        l->setColour (juce::ListBox::outlineColourId, juce::Colours::transparentBlack);
        addAndMakeVisible (*l);
    }
    chainList.setMultipleSelectionEnabled (false);
    for (auto* b : { &saveClip, &loadClip, &deleteClip, &selectBtn, &selectAll, &addToChain, &up, &down, &remove, &repPlus, &repMinus, &clearChain, &build,
                     &addSeq, &exportMidiBtn, &exportMp3Btn, &exportWavBtn })
        addAndMakeVisible (*b);
    for (auto* c : { (juce::Component*) &playBtn, (juce::Component*) &stopBtn, (juce::Component*) &dragZone })
        addAndMakeVisible (*c);

    addSeq.setTooltip ("Save the clip that is in the sequencer to the library and add it to the end of the chain");
    addSeq.onClick = [this]
    {
        proc.addCurrentToChain();
        refresh();
        if (onStatus) onStatus ("Added \"" + proc.getClip().name + "\" to the pattern chain (part " + juce::String (proc.chain.size()) + ")");
    };
    playBtn.setClickingTogglesState (true);
    playBtn.setTooltip ("Play the pattern chain from the start (LOOP / SINGLE decide whether it repeats)");
    playBtn.onClick = [this]
    {
        if (playBtn.getToggleState())
        {
            if (proc.chain.empty()) { playBtn.setToggleState (false, juce::dontSendNotification); if (onStatus) onStatus ("Add clips to the chain first"); return; }
            proc.playChain();
            if (onStatus) onStatus ("Playing the pattern chain");
        }
        else proc.stopChain();
    };
    stopBtn.setTooltip ("Stop the pattern chain");
    stopBtn.onClick = [this] { proc.stopChain(); playBtn.setToggleState (false, juce::dontSendNotification); };
    exportMidiBtn.setTooltip ("Export the whole pattern chain as MIDI (what you hear: chords, strum, octave)");
    exportMp3Btn.setTooltip ("Render the pattern chain and export MP3 (instrument, FX and Mixer)");
    exportWavBtn.setTooltip ("Render the pattern chain and export WAV (instrument, FX and Mixer)");
    exportMidiBtn.onClick = [this] { exportChain ("mid"); };
    exportMp3Btn.onClick = [this] { exportChain ("mp3"); };
    exportWavBtn.onClick = [this] { exportChain ("wav"); };
    dragZone.setTooltip ("Drag the whole pattern chain into your DAW as a MIDI file");
    dragZone.makeFile = [this] { return proc.writeTempMidiForDrag (proc.chainClip()); };
    build.setToggleState (true, juce::dontSendNotification);
    selectBtn.setTooltip ("Toggle selection of the highlighted clip (multi-select)");

    keyBox.addItemList (Theory::keyNames(), 1);
    for (int i = 0; i < (int) Theory::scales().size(); ++i) scaleBox.addItem (Theory::scales()[(size_t) i].name, i + 1);
    progBox.setEditableText (true);
    progBox.addItemList (Theory::progressionPresets(), 1);
    bpm.setSliderStyle (juce::Slider::IncDecButtons);
    bpm.setRange (30, 240, 1);
    bpm.setTextBoxStyle (juce::Slider::TextBoxLeft, false, 50, 22);
    for (auto* c : { (juce::Component*) &keyBox, (juce::Component*) &scaleBox, (juce::Component*) &progBox, (juce::Component*) &bpm, (juce::Component*) &chainInfo })
        addAndMakeVisible (*c);
    chainInfo.setJustificationType (juce::Justification::centredLeft);
    chainInfo.setFont (juce::Font (juce::FontOptions (13.0f)));

    saveClip.onClick = [this] { proc.saveClipToLibrary(); refresh(); if (onStatus) onStatus ("Saved \"" + proc.getClip().name + "\" to the library"); };
    loadClip.onClick = [this]
    {
        const int r = libList.getSelectedRow();
        if (r >= 0 && r < (int) proc.library.size()) proc.commitClip (proc.library[(size_t) r]);
    };
    deleteClip.onClick = [this]
    {
        auto sel = libList.getSelectedRows();
        for (int i = sel.size() - 1; i >= 0; --i)
        {
            const int idx = sel[i];
            if (idx < 0 || idx >= (int) proc.library.size()) continue;
            proc.library.erase (proc.library.begin() + idx);
            proc.chain.erase (std::remove_if (proc.chain.begin(), proc.chain.end(), [idx] (const ChainEntry& e) { return e.clipIndex == idx; }), proc.chain.end());
            for (auto& e : proc.chain) if (e.clipIndex > idx) --e.clipIndex;
        }
        libList.deselectAllRows();
        refresh();
    };
    selectBtn.onClick = [this]
    {
        const int r = juce::jmax (0, libList.getLastRowSelected());
        if (libList.isRowSelected (r)) libList.deselectRow (r);
        else libList.selectRow (r, false, false);
    };
    selectAll.onClick = [this] { libList.selectRangeOfRows (0, (int) proc.library.size() - 1); };
    addToChain.onClick = [this]
    {
        auto sel = libList.getSelectedRows();
        for (int i = 0; i < sel.size(); ++i) proc.chain.push_back ({ sel[i], 1 });
        refresh();
    };
    up.onClick = [this]
    {
        const int r = chainList.getSelectedRow();
        if (r > 0) { std::swap (proc.chain[(size_t) r], proc.chain[(size_t) r - 1]); chainList.selectRow (r - 1); refresh(); }
    };
    down.onClick = [this]
    {
        const int r = chainList.getSelectedRow();
        if (r >= 0 && r + 1 < (int) proc.chain.size()) { std::swap (proc.chain[(size_t) r], proc.chain[(size_t) r + 1]); chainList.selectRow (r + 1); refresh(); }
    };
    remove.onClick = [this]
    {
        const int r = chainList.getSelectedRow();
        if (r >= 0 && r < (int) proc.chain.size()) { proc.chain.erase (proc.chain.begin() + r); refresh(); }
    };
    repPlus.onClick = [this] { const int r = chainList.getSelectedRow(); if (r >= 0 && r < (int) proc.chain.size()) { proc.chain[(size_t) r].repeats = juce::jmin (16, proc.chain[(size_t) r].repeats + 1); refresh(); } };
    repMinus.onClick = [this] { const int r = chainList.getSelectedRow(); if (r >= 0 && r < (int) proc.chain.size()) { proc.chain[(size_t) r].repeats = juce::jmax (1, proc.chain[(size_t) r].repeats - 1); refresh(); } };
    clearChain.onClick = [this] { proc.chain.clear(); refresh(); };
    build.onClick = [this]
    {
        if (proc.chain.empty()) { if (onStatus) onStatus ("Add clips to the chain first"); return; }
        proc.buildChainIntoSequencer();
        if (onStatus) onStatus ("Chain built: \"" + proc.getClip().name + "\"  (" + juce::String (proc.getClip().numBars()) + " bars)");
    };

    keyBox.onChange = [this] { applyChainContext(); };
    scaleBox.onChange = [this] { applyChainContext(); };
    progBox.onChange = [this] { applyChainContext(); };
    bpm.onValueChange = [this] { applyChainContext(); };

    proc.addChangeListener (this);
    refresh();
    startTimerHz (15);
}

PatternPanel::~PatternPanel() { proc.removeChangeListener (this); }

void PatternPanel::timerCallback()
{
    const bool on = proc.isChainPlaying();
    if (playBtn.getToggleState() != on) playBtn.setToggleState (on, juce::dontSendNotification);
    int row = -1;
    if (on)
    {
        // which chain part is sounding: walk the parts' lengths (repeats included)
        const double ph = proc.getChainPlayheadBeat();
        double acc = 0;
        for (int i = 0; i < (int) proc.chain.size(); ++i)
        {
            const auto& e = proc.chain[(size_t) i];
            if (e.clipIndex < 0 || e.clipIndex >= (int) proc.library.size()) continue;
            acc += proc.library[(size_t) e.clipIndex].lengthBeats * e.repeats;
            if (ph < acc) { row = i; break; }
        }
    }
    if (row != playingRow) { playingRow = row; chainList.repaint(); }
}

void PatternPanel::exportChain (const juce::String& ext)
{
    if (proc.chain.empty()) { if (onStatus) onStatus ("Add clips to the chain first"); return; }
    const auto clip = proc.chainClip();
    auto def = ClipIO::userSubDir ("Exports").getChildFile (ClipIO::safeFileName (proc.exportBaseName (clip)) + "." + ext);
    chooser = std::make_unique<juce::FileChooser> ("Export pattern chain", def, "*." + ext);
    chooser->launchAsync (juce::FileBrowserComponent::saveMode | juce::FileBrowserComponent::warnAboutOverwriting,
        [this, ext, clip] (const juce::FileChooser& fc)
        {
            auto f = fc.getResult();
            if (f == juce::File()) return;
            f = f.withFileExtension (ext);
            bool ok = false;
            if (ext == "mid") ok = proc.exportClipMidi (clip, f);
            else
            {
                if (onStatus) onStatus ("Rendering " + f.getFileName() + "...");
                ok = proc.exportClipAudio (clip, f, 1, 5.0);
            }
            if (onStatus) onStatus (ok ? "Exported pattern chain: " + f.getFileName() : "Pattern chain export failed");
        });
}

void PatternPanel::applyChainContext()
{
    if (proc.chain.empty()) return;
    const int idx = proc.chain.front().clipIndex;
    if (idx < 0 || idx >= (int) proc.library.size()) return;
    auto& first = proc.library[(size_t) idx];
    if (keyBox.getSelectedId() > 0 && scaleBox.getSelectedId() > 0)
        Transforms::conformTo (first, keyBox.getSelectedId() - 1, scaleBox.getSelectedId() - 1);
    first.bpm = bpm.getValue();
    if (progBox.getText().isNotEmpty()) first.progression = Theory::parseProgression (progBox.getText());
    chainList.repaint();
    libList.repaint();
}

void PatternPanel::refresh()
{
    libList.updateContent();
    chainList.updateContent();
    libList.repaint();
    chainList.repaint();
    const bool has = ! proc.chain.empty() && proc.chain.front().clipIndex < (int) proc.library.size();
    for (auto* c : { (juce::Component*) &playBtn, (juce::Component*) &stopBtn, (juce::Component*) &exportMidiBtn,
                     (juce::Component*) &exportMp3Btn, (juce::Component*) &exportWavBtn, (juce::Component*) &dragZone, (juce::Component*) &build })
        c->setEnabled (has);
    for (auto* c : { (juce::Component*) &keyBox, (juce::Component*) &scaleBox, (juce::Component*) &progBox, (juce::Component*) &bpm })
        c->setEnabled (has);
    if (has)
    {
        const auto& f = proc.library[(size_t) proc.chain.front().clipIndex];
        keyBox.setSelectedId (f.key + 1, juce::dontSendNotification);
        scaleBox.setSelectedId (f.scaleIndex + 1, juce::dontSendNotification);
        bpm.setValue (f.bpm, juce::dontSendNotification);
        progBox.setText (Theory::progressionToText (f.progression, f.scale()), juce::dontSendNotification);
        double beats = 0;
        for (auto& e : proc.chain)
            if (e.clipIndex < (int) proc.library.size()) beats += proc.library[(size_t) e.clipIndex].lengthBeats * e.repeats;
        chainInfo.setText ("Chain: " + juce::String (proc.chain.size()) + " parts, " + juce::String (beats / f.beatsPerBar(), 1)
                           + " bars. All parts follow the first clip's key, scale and BPM.", juce::dontSendNotification);
    }
    else chainInfo.setText ("Press \"+ Add Sequencer To Chain\", or save clips, select them and add them to the chain.", juce::dontSendNotification);
}

void PatternPanel::paint (juce::Graphics& g)
{
    const auto& t = th (*this);
    drawSection (g, libArea, "Clip library (recordings & saved clips)", t);
    drawSection (g, chainArea, "Pattern chain", t);
    drawSection (g, ctxArea, "Chain key / scale / bpm / progression", t);
}

void PatternPanel::resized()
{
    auto r = getLocalBounds().reduced (6);
    libArea = r.removeFromLeft (r.getWidth() * 38 / 100);
    r.removeFromLeft (6);
    ctxArea = r.removeFromRight (280);
    r.removeFromRight (6);
    chainArea = r;

    {
        auto a = libArea.reduced (8).withTrimmedTop (16);
        auto btns = a.removeFromBottom (30);
        const int bw = btns.getWidth() / 6;
        for (auto* b : { &saveClip, &loadClip, &deleteClip, &selectBtn, &selectAll, &addToChain })
            b->setBounds (btns.removeFromLeft (bw).reduced (2, 1));
        libList.setBounds (a.withTrimmedBottom (4));
    }
    {
        auto a = chainArea.reduced (8).withTrimmedTop (16);
        // top row: transport, add the sequencer clip, export
        auto top = a.removeFromTop (30);
        playBtn.setBounds (top.removeFromLeft (38).reduced (2, 1));
        stopBtn.setBounds (top.removeFromLeft (38).reduced (2, 1));
        top.removeFromLeft (6);
        addSeq.setBounds (top.removeFromLeft (190).reduced (2, 1));
        exportWavBtn.setBounds (top.removeFromRight (50).reduced (2, 1));
        exportMp3Btn.setBounds (top.removeFromRight (50).reduced (2, 1));
        exportMidiBtn.setBounds (top.removeFromRight (50).reduced (2, 1));
        dragZone.setBounds (top.removeFromRight (96).reduced (2, 0));
        a.removeFromTop (4);
        auto btns = a.removeFromBottom (30);
        const int bw = btns.getWidth() / 8;
        for (auto* b : { &up, &down, &remove, &repPlus, &repMinus, &clearChain })
            b->setBounds (btns.removeFromLeft (bw).reduced (2, 1));
        build.setBounds (btns.reduced (2, 1));
        chainList.setBounds (a.withTrimmedBottom (4));
    }
    {
        auto a = ctxArea.reduced (10).withTrimmedTop (16);
        auto row = [&a] () { auto x = a.removeFromTop (28); a.removeFromTop (4); return x; };
        auto r1 = row(); keyBox.setBounds (r1.removeFromLeft (70)); r1.removeFromLeft (4); scaleBox.setBounds (r1);
        auto r2 = row(); bpm.setBounds (r2.removeFromLeft (130)); r2.removeFromLeft (4); progBox.setBounds (r2);
        chainInfo.setBounds (a);
    }
}
} // namespace arp
