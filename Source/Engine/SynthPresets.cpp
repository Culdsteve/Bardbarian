#include "SynthPresets.h"
#include "Clip.h"

namespace arp::SynthPresets
{
namespace
{
    using KV = std::initializer_list<std::pair<const char*, float>>;

    // instrument indices (bard::Instrument) and their layer values (index + 1)
    enum : int { Hn = 0, Tp, Tb, Tu, Ti, Lo, Hi, Ch, Ob, Pc, Fl };
    constexpr float L (int inst) { return (float) (inst + 1); }
    enum : int { BronzeHall = 0, ForgedSteel, DryStudio, Cavern, Tender };

    SynthPreset make (const char* cat, const char* name, int inst1, int hall, KV kv)
    {
        SynthPreset p;
        p.category = cat;
        p.name = name;
        p.values = collectValues (defaultsOf (SynthParams::descriptors()), SynthParams::descriptors());
        p.values["s_inst1"] = (float) inst1;
        p.values["s_hall"] = (float) hall;
        for (auto& e : kv) p.values[e.first] = e.second;
        return p;
    }
}

juce::StringArray categories()
{
    return { "Brass", "Strings", "Percussion", "Choir", "Woodwinds", "Tutti" };
}

const std::vector<SynthPreset>& factory()
{
    static const std::vector<SynthPreset> p {
        // ---------------- Brass
        make ("Brass", "Horn Section", Hn, BronzeHall, {}),
        make ("Brass", "Thunder Horns", Hn, BronzeHall, { { "s_inst2", L (Hn) }, { "s_oct2", -1 }, { "s_mix2", -3 }, { "s_inst3", L (Tb) }, { "s_oct3", -1 }, { "s_mix3", -4 }, { "s_drive", 0.6f } }),
        make ("Brass", "Steel Trumpets", Tp, BronzeHall, { { "s_bright", 0.6f } }),
        make ("Brass", "Brass Choir", Hn, BronzeHall, { { "s_inst2", L (Tp) }, { "s_mix2", -4 }, { "s_inst3", L (Tb) }, { "s_oct3", -1 }, { "s_mix3", -3 } }),
        make ("Brass", "Bronze Trombones", Tb, BronzeHall, { { "s_drive", 0.6f } }),
        make ("Brass", "Doom Tuba", Tu, Cavern, { { "s_inst2", L (Tb) }, { "s_mix2", -5 } }),
        make ("Brass", "Marcato War Brass", Hn, ForgedSteel, { { "s_inst2", L (Tb) }, { "s_oct2", -1 }, { "s_mix2", -2 }, { "s_inst3", L (Tu) }, { "s_oct3", -1 }, { "s_mix3", -4 },
                                                                 { "s_marcato", 0.75f }, { "s_bright", 0.62f }, { "s_drive", 0.62f } }),
        make ("Brass", "Heroic Fanfare", Tp, BronzeHall, { { "s_inst2", L (Hn) }, { "s_oct2", -1 }, { "s_mix2", -2 }, { "s_marcato", 0.65f } }),
        // ---------------- Strings
        make ("Strings", "Low Strings Ostinato", Lo, BronzeHall, { { "s_attack", 0.35f }, { "s_release", 0.4f } }),
        make ("Strings", "High Strings", Hi, BronzeHall, {}),
        make ("Strings", "Full Strings", Hi, BronzeHall, { { "s_inst2", L (Lo) }, { "s_oct2", -1 }, { "s_mix2", -2 } }),
        make ("Strings", "Battle Strings", Hi, ForgedSteel, { { "s_inst2", L (Lo) }, { "s_oct2", -1 }, { "s_mix2", -1 }, { "s_attack", 0.25f }, { "s_release", 0.35f }, { "s_bright", 0.62f } }),
        make ("Strings", "Grinding Wheel", Lo, ForgedSteel, { { "s_inst2", L (Tu) }, { "s_mix2", -6 }, { "s_drive", 0.7f }, { "s_attack", 0.3f } }),
        make ("Strings", "Strings & Horns", Hi, BronzeHall, { { "s_inst2", L (Hn) }, { "s_oct2", -1 }, { "s_mix2", -3 } }),
        // ---------------- Percussion
        make ("Percussion", "War Timpani", Ti, BronzeHall, {}),
        make ("Percussion", "Timpani & Gran Cassa", Ti, BronzeHall, { { "s_inst2", L (Pc) }, { "s_oct2", -1 }, { "s_mix2", -5 } }),
        make ("Percussion", "Battle Drums", Pc, ForgedSteel, { { "s_marcato", 0.7f } }),
        make ("Percussion", "Anvil Forge", Ti, ForgedSteel, { { "s_inst2", L (Pc) }, { "s_oct2", 2 }, { "s_mix2", -6 } }),
        make ("Percussion", "Thunder Low Strings", Lo, BronzeHall, { { "s_inst2", L (Ti) }, { "s_mix2", -2 }, { "s_attack", 0.3f } }),
        // ---------------- Choir
        make ("Choir", "Barbarian Choir", Ch, BronzeHall, {}),
        make ("Choir", "Choir & Trombones", Ch, BronzeHall, { { "s_inst2", L (Tb) }, { "s_oct2", -1 }, { "s_mix2", -4 } }),
        make ("Choir", "Funeral Choir", Ch, Cavern, { { "s_inst2", L (Hn) }, { "s_oct2", -1 }, { "s_mix2", -6 }, { "s_attack", 0.65f }, { "s_marcato", 0.35f } }),
        make ("Choir", "Chant of Doom", Ch, Cavern, { { "s_inst2", L (Lo) }, { "s_oct2", -1 }, { "s_mix2", -4 }, { "s_drive", 0.62f }, { "s_marcato", 0.7f } }),
        // ---------------- Woodwinds
        make ("Woodwinds", "Solo Oboe", Ob, Tender, {}),
        make ("Woodwinds", "Flute of the Steppe", Fl, Tender, {}),
        make ("Woodwinds", "Oboe & Strings", Ob, Tender, { { "s_inst2", L (Hi) }, { "s_oct2", -1 }, { "s_mix2", -6 } }),
        make ("Woodwinds", "Tender Duet", Fl, Tender, { { "s_inst2", L (Ob) }, { "s_oct2", -1 }, { "s_mix2", -2 } }),
        // ---------------- Tutti
        make ("Tutti", "Thunderous Tutti", Hn, BronzeHall, { { "s_inst2", L (Lo) }, { "s_oct2", -1 }, { "s_mix2", -2 }, { "s_inst3", L (Ti) }, { "s_oct3", -1 }, { "s_mix3", -3 } }),
        make ("Tutti", "Steel & Thunder", Tp, ForgedSteel, { { "s_inst2", L (Tb) }, { "s_oct2", -1 }, { "s_mix2", -2 }, { "s_inst3", L (Ti) }, { "s_oct3", -2 }, { "s_mix3", -2 } }),
        make ("Tutti", "Epic Unison", Hi, BronzeHall, { { "s_inst2", L (Hn) }, { "s_mix2", -3 }, { "s_inst3", L (Lo) }, { "s_oct3", -1 }, { "s_mix3", -3 } }),
        make ("Tutti", "Pyre Chorale", Tb, Cavern, { { "s_inst2", L (Ch) }, { "s_oct2", 1 }, { "s_mix2", -3 }, { "s_inst3", L (Tu) }, { "s_oct3", -1 }, { "s_mix3", -5 }, { "s_attack", 0.62f } }),
        make ("Tutti", "Riders of Wrath", Hn, Cavern, { { "s_inst2", L (Ch) }, { "s_mix2", -3 }, { "s_inst3", L (Pc) }, { "s_oct3", -1 }, { "s_mix3", -8 }, { "s_marcato", 0.7f } }),
    };
    return p;
}

juce::File userFolder() { return ClipIO::userSubDir ("Synth Presets"); }

juce::ValueTree toValueTree (const SynthPreset& p)
{
    juce::ValueTree v ("SYNTHPRESET");
    v.setProperty ("name", p.name, nullptr);
    v.setProperty ("category", p.category, nullptr);
    for (auto& kv : p.values) v.setProperty (kv.first, kv.second, nullptr);
    return v;
}

SynthPreset fromValueTree (const juce::ValueTree& v)
{
    SynthPreset p;
    p.factory = false;
    p.name = v.getProperty ("name", "User").toString();
    p.category = v.getProperty ("category", "User").toString();
    p.values = collectValues (defaultsOf (SynthParams::descriptors()), SynthParams::descriptors());
    for (auto& d : SynthParams::descriptors())
        if (v.hasProperty (d.id)) p.values[d.id] = (float) (double) v.getProperty (d.id);
    return p;
}

bool saveUser (const SynthPreset& p)
{
    auto xml = toValueTree (p).createXml();
    return xml != nullptr && xml->writeTo (userFolder().getChildFile (ClipIO::safeFileName (p.name) + ".bbsynth"));
}

std::vector<SynthPreset> all()
{
    auto v = factory();
    for (auto& f : userFolder().findChildFiles (juce::File::findFiles, false, "*.bbsynth"))
        if (auto xml = juce::XmlDocument::parse (f))
        {
            auto p = fromValueTree (juce::ValueTree::fromXml (*xml));
            p.category = "User";
            v.push_back (p);
        }
    return v;
}

SynthPreset randomIntelligent (juce::Random& r, const juce::String& category)
{
    const auto& f = factory();
    std::vector<const SynthPreset*> pool;
    for (auto& p : f) if (category.isEmpty() || p.category == category) pool.push_back (&p);
    if (pool.empty()) for (auto& p : f) pool.push_back (&p);
    SynthPreset out = *pool[(size_t) r.nextInt ((int) pool.size())];

    // vary the voicing around the archetype, inside musically safe ranges
    auto jitter = [&] (const char* id, float amt, float lo, float hi)
    {
        auto& v = out.values[id];
        v = juce::jlimit (lo, hi, v + (r.nextFloat() * 2.0f - 1.0f) * amt);
    };
    jitter ("s_bright", 0.15f, 0.25f, 0.8f);
    jitter ("s_attack", 0.12f, 0.15f, 0.8f);
    jitter ("s_release", 0.12f, 0.2f, 0.8f);
    jitter ("s_ensemble", 0.2f, 0.2f, 0.85f);
    jitter ("s_drive", 0.15f, 0.3f, 0.85f);
    jitter ("s_vibrato", 0.15f, 0.2f, 0.75f);
    jitter ("s_tone", 0.2f, 0.25f, 0.75f);
    jitter ("s_marcato", 0.12f, 0.35f, 0.85f);
    jitter ("s_hallMix", 0.06f, 0.15f, 0.45f);
    if (r.nextFloat() < 0.3f) out.values["s_hall"] = (float) r.nextInt (SynthParams::hallNames().size());

    // sometimes thicken a single-instrument archetype with a doubling an octave below
    if (out.values["s_inst2"] < 0.5f && r.nextFloat() < 0.4f)
    {
        static const int lowDoublers[] = { Hn, Tb, Tu, Lo, Ti };
        out.values["s_inst2"] = L (lowDoublers[r.nextInt (5)]);
        out.values["s_oct2"] = -1;
        out.values["s_mix2"] = -3.0f - r.nextFloat() * 4.0f;
    }

    static const juce::StringArray prefix { "Iron", "Blood", "Bronze", "Storm", "Ash", "War", "Grim", "Wolf", "Steel", "Thunder", "Ember", "Raven" };
    out.name = prefix[r.nextInt (prefix.size())] + " " + out.name;
    out.factory = false;
    return out;
}
} // namespace arp::SynthPresets
