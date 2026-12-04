#include "SynthPanel.h"

namespace arp
{
ParamGroupPanel::ParamGroupPanel (BardbarianProcessor& p, std::vector<Group> g) : proc (p), groups (std::move (g))
{
    addAndMakeVisible (header);
    for (auto& grp : groups)
    {
        std::vector<Item> row;
        for (auto& id : grp.ids)
        {
            Item it;
            auto* param = proc.apvts.getParameter (id);
            if (param == nullptr) continue;
            if (auto* ch = dynamic_cast<juce::AudioParameterChoice*> (param))
            {
                it.combo = std::make_unique<juce::ComboBox>();
                it.combo->addItemList (ch->choices, 1);
                it.comboLabel = std::make_unique<juce::Label> (id, param->getName (32).toUpperCase());
                it.comboLabel->setFont (juce::Font (juce::FontOptions (12.0f, juce::Font::bold)));
                it.comboLabel->setJustificationType (juce::Justification::centred);
                addAndMakeVisible (*it.combo);
                addAndMakeVisible (*it.comboLabel);
                it.comboAtt = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment> (proc.apvts, id, *it.combo);
            }
            else if (dynamic_cast<juce::AudioParameterBool*> (param) != nullptr)
            {
                auto name = param->getName (32);
                name = name.replace (" On", "").trim();
                it.toggle = std::make_unique<ParamToggle> (proc.apvts, id, id.endsWith ("On") ? "ON" : name);
                addAndMakeVisible (*it.toggle);
            }
            else
            {
                auto cap = param->getName (32);
                for (auto prefix : { "Chorus ", "Delay ", "Reverb ", "Echo ", "Comp ", "Limiter " })
                    if (cap.startsWith (prefix) && cap.length() > juce::String (prefix).length() + 1) cap = cap.fromFirstOccurrenceOf (prefix, false, false);
                it.knob = std::make_unique<LabeledKnob> (proc.apvts, id, cap);
                addAndMakeVisible (*it.knob);
            }
            row.push_back (std::move (it));
        }
        items.push_back (std::move (row));
    }
}

void ParamGroupPanel::paint (juce::Graphics& g)
{
    const auto* lf = dynamic_cast<FantasyLookAndFeel*> (&getLookAndFeel());
    const auto& t = lf ? lf->theme() : Themes::all().front();
    for (size_t i = 0; i < groups.size() && i < groupBounds.size(); ++i)
        drawSection (g, groupBounds[i], groups[i].title, t);
}

void ParamGroupPanel::resized()
{
    auto r = getLocalBounds().reduced (6);
    header.setBounds (r.removeFromTop (headerHeight));
    r.removeFromTop (4);

    int totalCols = 0;
    for (auto& g : groups) totalCols += g.columns;
    const int gap = 6;
    const float colW = (float) (r.getWidth() - gap * ((int) groups.size() - 1)) / (float) juce::jmax (1, totalCols);
    groupBounds.clear();
    int x = r.getX();
    for (size_t gi = 0; gi < groups.size(); ++gi)
    {
        const int w = (int) std::round (colW * groups[gi].columns);
        auto gb = juce::Rectangle<int> (x, r.getY(), w, r.getHeight());
        groupBounds.push_back (gb);
        x += w + gap;

        auto inner = gb.reduced (4).withTrimmedTop (16);
        // toggles go in the title row, right aligned
        auto titleRow = gb.reduced (6, 2).removeFromTop (16);
        auto& row = items[gi];
        std::vector<Item*> cells;
        for (auto& it : row)
        {
            if (it.toggle)
            {
                const bool isOn = it.toggle->getButtonText() == "ON";
                it.toggle->setBounds (titleRow.removeFromRight (isOn ? 34 : 62).reduced (1, 0));
                titleRow.removeFromRight (3);
            }
            else cells.push_back (&it);
        }
        const int cols = juce::jmax (1, groups[gi].columns);
        const int rows = juce::jmax (1, ((int) cells.size() + cols - 1) / cols);
        const int cw = inner.getWidth() / cols;
        const int ch = inner.getHeight() / rows;
        for (size_t c = 0; c < cells.size(); ++c)
        {
            const int cx = (int) c % cols, cy = (int) c / cols;
            auto cell = juce::Rectangle<int> (inner.getX() + cx * cw, inner.getY() + cy * ch, cw, ch).reduced (2, 1);
            if (cells[c]->knob)
            {
                // short, wide cells: value box beside the knob so the knob gets the full height
                auto& sl = cells[c]->knob->slider;
                if (cell.getWidth() > cell.getHeight() * 3 / 2 && cell.getHeight() < 90)
                    sl.setTextBoxStyle (juce::Slider::TextBoxRight, false, juce::jmin (70, cell.getWidth() / 2 - 8), 18);
                else
                    sl.setTextBoxStyle (juce::Slider::TextBoxBelow, false, 70, 16);
                cells[c]->knob->setBounds (cell);
            }
            else if (cells[c]->combo)
            {
                cells[c]->comboLabel->setBounds (cell.removeFromTop (18));
                cells[c]->combo->setBounds (cell.withSizeKeepingCentre (cell.getWidth(), juce::jmin (26, cell.getHeight())));
            }
        }
    }
}

// ============================================================================ SynthPanel
static std::vector<ParamGroupPanel::Group> synthGroups()
{
    return {
        { "Section Layers", { "s_inst1", "s_inst2", "s_inst3" }, 2 },
        { "Octaves & Levels", { "s_oct1", "s_oct2", "s_oct3", "s_level", "s_mix2", "s_mix3" }, 3 },
        { "Hall", { "s_hall", "s_hallSize", "s_hallMix", "s_width", "s_pan" }, 3 },
        { "Character", { "s_bright", "s_attack", "s_release", "s_ensemble", "s_drive", "s_vibrato", "s_tone", "s_marcato" }, 4 },
    };
}

SynthPanel::SynthPanel (BardbarianProcessor& p) : ParamGroupPanel (p, synthGroups())
{
    presetLabel.setText ("ORCHESTRA PRESET", juce::dontSendNotification);
    templateLabel.setText ("INSTRUMENT TEMPLATE", juce::dontSendNotification);
    for (auto* l : { &presetLabel, &templateLabel })
    {
        l->setFont (juce::Font (juce::FontOptions (12.0f, juce::Font::bold)));
        header.addAndMakeVisible (*l);
    }
    for (auto* c : { (juce::Component*) &presetBox, (juce::Component*) &prevBtn, (juce::Component*) &nextBtn,
                     (juce::Component*) &randomBtn, (juce::Component*) &randomCategory, (juce::Component*) &savePresetBtn,
                     (juce::Component*) &templateBox })
        header.addAndMakeVisible (*c);

    randomCategory.addItem ("Any category", 1);
    randomCategory.addItemList (SynthPresets::categories(), 2);
    randomCategory.setSelectedId (1, juce::dontSendNotification);
    randomCategory.setTooltip ("Archetype used by the intelligent random preset generator");
    randomBtn.setTooltip ("Intelligent random preset: picks an archetype and varies it musically");

    presetBox.onChange = [this] { loadPresetIndex (presetBox.getSelectedId() - 1); };
    prevBtn.onClick = [this] { loadPresetIndex (juce::jmax (0, presetBox.getSelectedId() - 2)); };
    nextBtn.onClick = [this] { loadPresetIndex (juce::jmin ((int) presets.size() - 1, presetBox.getSelectedId())); };
    randomBtn.onClick = [this]
    {
        proc.randomSynthPreset (randomCategory.getSelectedId() > 1 ? randomCategory.getText() : juce::String());
        presetBox.setText (proc.currentPresetName + "  (random)", juce::dontSendNotification);
        if (onStatus) onStatus ("Random preset: " + proc.currentPresetName);
    };
    savePresetBtn.onClick = [this]
    {
        auto* w = new juce::AlertWindow ("Save Synth Preset", "Name your preset:", juce::MessageBoxIconType::NoIcon);
        w->addTextEditor ("name", proc.currentPresetName);
        w->addButton ("Save", 1, juce::KeyPress (juce::KeyPress::returnKey));
        w->addButton ("Cancel", 0, juce::KeyPress (juce::KeyPress::escapeKey));
        w->enterModalState (true, juce::ModalCallbackFunction::create ([this, w] (int r)
        {
            if (r == 1)
            {
                auto name = w->getTextEditorContents ("name").trim();
                if (name.isNotEmpty() && SynthPresets::saveUser (proc.currentSynthAsPreset (name)))
                {
                    proc.currentPresetName = name;
                    refreshPresetList();
                    if (onStatus) onStatus ("Saved synth preset \"" + name + "\"");
                }
            }
        }), true);
    };

    templateBox.setTextWhenNothingSelected ("Instrument templates...");
    templateBox.onChange = [this]
    {
        const int id = templateBox.getSelectedId();
        templateBox.setSelectedId (0, juce::dontSendNotification);
        if (id == 1)
        {
            auto* w = new juce::AlertWindow ("Save Instrument Template", "Template name:", juce::MessageBoxIconType::NoIcon);
            w->addTextEditor ("name", proc.currentPresetName);
            w->addButton ("Save", 1, juce::KeyPress (juce::KeyPress::returnKey));
            w->addButton ("Cancel", 0, juce::KeyPress (juce::KeyPress::escapeKey));
            w->enterModalState (true, juce::ModalCallbackFunction::create ([this, w] (int r)
            {
                if (r == 1 && proc.saveInstrumentTemplate (w->getTextEditorContents ("name")))
                {
                    refreshTemplates();
                    if (onStatus) onStatus ("Instrument template saved");
                }
            }), true);
        }
        else if (id == 2) BardbarianProcessor::instrumentTemplateDir().revealToUser();
        else if (id >= 100)
        {
            auto files = BardbarianProcessor::instrumentTemplateDir().findChildFiles (juce::File::findFiles, false, "*.bbinst");
            files.sort();
            if (id - 100 < files.size() && proc.loadInstrumentTemplate (files[id - 100]))
                if (onStatus) onStatus ("Loaded instrument template " + files[id - 100].getFileNameWithoutExtension());
        }
    };

    refreshPresetList();
    refreshTemplates();
    proc.addChangeListener (this);
}

SynthPanel::~SynthPanel() { proc.removeChangeListener (this); }

void SynthPanel::refreshTemplates()
{
    templateBox.clear (juce::dontSendNotification);
    templateBox.addItem ("Save current as template...", 1);
    templateBox.addItem ("Open template folder", 2);
    templateBox.addSeparator();
    auto files = BardbarianProcessor::instrumentTemplateDir().findChildFiles (juce::File::findFiles, false, "*.bbinst");
    files.sort();
    for (int i = 0; i < files.size(); ++i) templateBox.addItem (files[i].getFileNameWithoutExtension(), 100 + i);
}

void SynthPanel::refreshPresetList()
{
    presets = SynthPresets::all();
    presetBox.clear (juce::dontSendNotification);
    juce::String lastCat;
    for (int i = 0; i < (int) presets.size(); ++i)
    {
        if (presets[(size_t) i].category != lastCat)
        {
            lastCat = presets[(size_t) i].category;
            presetBox.addSectionHeading (lastCat);
        }
        presetBox.addItem (presets[(size_t) i].name, i + 1);
    }
    changeListenerCallback (nullptr);
}

void SynthPanel::loadPresetIndex (int i)
{
    if (i < 0 || i >= (int) presets.size()) return;
    proc.applySynthPreset (presets[(size_t) i]);
    presetBox.setSelectedId (i + 1, juce::dontSendNotification);
    if (onStatus) onStatus ("Synth preset: " + presets[(size_t) i].name + "  (" + presets[(size_t) i].category + ")");
}

void SynthPanel::changeListenerCallback (juce::ChangeBroadcaster*)
{
    for (int i = 0; i < (int) presets.size(); ++i)
        if (presets[(size_t) i].name == proc.currentPresetName)
        {
            presetBox.setSelectedId (i + 1, juce::dontSendNotification);
            return;
        }
    presetBox.setText (proc.currentPresetName, juce::dontSendNotification);
}

void SynthPanel::resized()
{
    ParamGroupPanel::resized();
    auto h = header.getLocalBounds();
    presetLabel.setBounds (h.removeFromLeft (100));
    prevBtn.setBounds (h.removeFromLeft (28).reduced (1, 3));
    presetBox.setBounds (h.removeFromLeft (260).reduced (2, 3));
    nextBtn.setBounds (h.removeFromLeft (28).reduced (1, 3));
    h.removeFromLeft (10);
    randomBtn.setBounds (h.removeFromLeft (130).reduced (2, 3));
    randomCategory.setBounds (h.removeFromLeft (170).reduced (2, 3));
    savePresetBtn.setBounds (h.removeFromLeft (110).reduced (2, 3));
    h.removeFromLeft (20);
    templateLabel.setBounds (h.removeFromLeft (150));
    templateBox.setBounds (h.removeFromLeft (240).reduced (2, 3));
}
} // namespace arp
