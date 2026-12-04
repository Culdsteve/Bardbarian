#pragma once
#include "HybridSynth.h"
#include <juce_data_structures/juce_data_structures.h>

namespace arp
{
struct SynthPreset
{
    juce::String name, category;
    ParamValues values;          // full set of s_* values
    bool factory = true;
};

namespace SynthPresets
{
    juce::StringArray categories();
    const std::vector<SynthPreset>& factory();
    /** Factory + user presets from Documents/Bardbarian/Synth Presets. */
    std::vector<SynthPreset> all();
    /** Picks an archetype from `category` (or any, if empty) then randomizes musically. */
    SynthPreset randomIntelligent (juce::Random&, const juce::String& category = {});

    bool saveUser (const SynthPreset&);
    juce::ValueTree toValueTree (const SynthPreset&);
    SynthPreset fromValueTree (const juce::ValueTree&);
    juce::File userFolder();
}
} // namespace arp
