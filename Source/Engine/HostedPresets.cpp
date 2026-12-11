#include "HostedPresets.h"

namespace arp::HostedPresets
{
juce::Array<juce::File> standardRoots()
{
    juce::Array<juce::File> c;
   #if JUCE_WINDOWS
    c.add (juce::File::getSpecialLocation (juce::File::userDocumentsDirectory).getChildFile ("VST3 Presets"));
    c.add (juce::File::getSpecialLocation (juce::File::userApplicationDataDirectory).getChildFile ("VST3 Presets"));
    c.add (juce::File::getSpecialLocation (juce::File::commonApplicationDataDirectory).getChildFile ("VST3 Presets"));
   #elif JUCE_MAC
    c.add (juce::File ("~/Library/Audio/Presets"));
    c.add (juce::File ("/Library/Audio/Presets"));
   #else
    c.add (juce::File ("~/.vst3/presets"));
    c.add (juce::File ("/usr/share/vst3/presets"));
    c.add (juce::File ("/usr/local/share/vst3/presets"));
   #endif
    juce::Array<juce::File> out;
    for (auto& f : c) if (f.isDirectory()) out.addIfNotAlreadyThere (f);
    return out;
}

namespace
{
    juce::String squash (const juce::String& s) { return s.toLowerCase().retainCharacters ("abcdefghijklmnopqrstuvwxyz0123456789"); }

    void collect (const juce::File& dir, juce::Array<juce::File>& out, int limit)
    {
        for (const auto& e : juce::RangedDirectoryIterator (dir, true, "*.vstpreset", juce::File::findFiles))
        {
            if (out.size() >= limit) return;
            out.addIfNotAlreadyThere (e.getFile());
        }
    }
}

juce::Array<juce::File> find (const juce::String& vendor, const juce::String& plugin,
                              const juce::Array<juce::File>& roots, const juce::File& bundle, int limit)
{
    juce::Array<juce::File> out;
    const auto v = squash (vendor), p = squash (plugin);
    if (p.isEmpty()) return out;
    for (auto& root : roots)
    {
        if (! root.isDirectory()) continue;
        juce::Array<juce::File> matchVendor, anyVendor;
        for (auto& vd : root.findChildFiles (juce::File::findDirectories, false))
            for (auto& pd : vd.findChildFiles (juce::File::findDirectories, false))
                if (squash (pd.getFileName()) == p)
                    (v.isNotEmpty() && squash (vd.getFileName()) == v ? matchVendor : anyVendor).add (pd);
        for (auto& d : (matchVendor.isEmpty() ? anyVendor : matchVendor)) collect (d, out, limit);
    }
    if (bundle.isDirectory())
    {
        auto res = bundle.getChildFile ("Contents").getChildFile ("Resources");
        if (res.isDirectory()) collect (res, out, limit);
    }
    out.sort();
    return out;
}

int pickOther (int count, int current, juce::Random& r)
{
    if (count <= 0) return -1;
    if (count == 1) return 0;
    if (current < 0 || current >= count) return r.nextInt (count);
    const int k = r.nextInt (count - 1);
    return k >= current ? k + 1 : k;
}
} // namespace arp::HostedPresets
