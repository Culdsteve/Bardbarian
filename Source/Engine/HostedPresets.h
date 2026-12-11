#pragma once
#include <juce_core/juce_core.h>

namespace arp
{
/** Finding presets for the hosted VST3 instrument (used by the Random Preset button and the dice). */
namespace HostedPresets
{
    /** The standard VST3 preset folders of this platform (only the ones that exist):
        Windows  Documents\VST3 Presets, %APPDATA%\VST3 Presets, %PROGRAMDATA%\VST3 Presets
        macOS    ~/Library/Audio/Presets, /Library/Audio/Presets
        Linux    ~/.vst3/presets, /usr/share/vst3/presets, /usr/local/share/vst3/presets */
    juce::Array<juce::File> standardRoots();

    /** Every *.vstpreset for a plugin: <root>/<vendor>/<plugin>/... (vendor and plugin folder names compared
        case-insensitively, any vendor folder accepted when the vendor doesn't match), plus the presets inside the
        plugin bundle (Contents/Resources). Sorted, at most `limit`. */
    juce::Array<juce::File> find (const juce::String& vendor, const juce::String& plugin,
                                  const juce::Array<juce::File>& roots, const juce::File& bundle = {}, int limit = 4000);

    /** A random index in [0, count) other than `current` (when there is a choice). */
    int pickOther (int count, int current, juce::Random&);
}
} // namespace arp
