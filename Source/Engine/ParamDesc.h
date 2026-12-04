#pragma once
#include <juce_core/juce_core.h>
#include <vector>
#include <map>

namespace arp
{
/** Engine-side parameter description, independent of the plugin wrapper so the
    headless renderer can share the exact same parameter set. */
template <typename Owner>
struct ParamDesc
{
    juce::String id, name;
    float minV = 0, maxV = 1, defV = 0;
    float centre = 0;              // skew centre (0 = linear)
    juce::StringArray choices;     // non-empty => choice parameter (value = index)
    bool isBool = false;
    float Owner::* member = nullptr;
    juce::String suffix;

    float clamp (float v) const { return juce::jlimit (minV, maxV, v); }
};

using ParamValues = std::map<juce::String, float>;

template <typename Owner>
inline void applyValues (Owner& o, const std::vector<ParamDesc<Owner>>& descs, const ParamValues& vals)
{
    for (auto& d : descs)
    {
        auto it = vals.find (d.id);
        if (it != vals.end()) o.*(d.member) = d.clamp (it->second);
    }
}

template <typename Owner>
inline ParamValues collectValues (const Owner& o, const std::vector<ParamDesc<Owner>>& descs)
{
    ParamValues v;
    for (auto& d : descs) v[d.id] = o.*(d.member);
    return v;
}

template <typename Owner>
inline Owner defaultsOf (const std::vector<ParamDesc<Owner>>& descs)
{
    Owner o;
    for (auto& d : descs) o.*(d.member) = d.defV;
    return o;
}
} // namespace arp
