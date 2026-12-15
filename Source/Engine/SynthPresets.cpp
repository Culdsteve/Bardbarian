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
    return { "Brass", "Strings", "Percussion", "Choir", "Woodwinds", "Tutti", "Low End", "Atmosphere" };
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
        // ---------------- Brass (more)
        make ("Brass", "Lone War Horn", Hn, Cavern, { { "s_ensemble", 0.15f }, { "s_vibrato", 0.3f }, { "s_attack", 0.45f } }),
        make ("Brass", "Horns of the North", Hn, Cavern, { { "s_ensemble", 0.7f }, { "s_attack", 0.55f }, { "s_inst2", L (Hn) }, { "s_oct2", -1 }, { "s_mix2", -4 } }),
        make ("Brass", "Bronze Fanfare", Tp, BronzeHall, { { "s_marcato", 0.75f }, { "s_bright", 0.66f }, { "s_inst2", L (Tp) }, { "s_oct2", -1 }, { "s_mix2", -3 } }),
        make ("Brass", "Iron Trombones", Tb, ForgedSteel, { { "s_drive", 0.72f }, { "s_marcato", 0.7f }, { "s_inst2", L (Tb) }, { "s_oct2", -1 }, { "s_mix2", -5 } }),
        make ("Brass", "Muted Horns", Hn, DryStudio, { { "s_bright", 0.28f }, { "s_tone", 0.3f }, { "s_attack", 0.55f } }),
        make ("Brass", "Soft Horn Chorale", Hn, Tender, { { "s_bright", 0.35f }, { "s_attack", 0.6f }, { "s_marcato", 0.3f }, { "s_inst2", L (Tb) }, { "s_oct2", -1 }, { "s_mix2", -6 } }),
        make ("Brass", "Blaring Trumpets", Tp, ForgedSteel, { { "s_bright", 0.78f }, { "s_drive", 0.7f }, { "s_marcato", 0.8f } }),
        make ("Brass", "Tuba & Horns", Tu, BronzeHall, { { "s_attack", 0.45f }, { "s_inst2", L (Hn) }, { "s_oct2", 1 }, { "s_mix2", -2 } }),
        make ("Brass", "Warlord Brass", Tb, ForgedSteel, { { "s_marcato", 0.85f }, { "s_drive", 0.75f }, { "s_inst2", L (Hn) }, { "s_oct2", 0 }, { "s_mix2", -2 }, { "s_inst3", L (Tu) }, { "s_oct3", -1 }, { "s_mix3", -3 } }),
        make ("Brass", "Distant Trumpet", Tp, Cavern, { { "s_bright", 0.42f }, { "s_hallMix", 0.45f }, { "s_level", -6 } }),
        make ("Brass", "Throne Room Brass", Hn, BronzeHall, { { "s_attack", 0.5f }, { "s_release", 0.6f }, { "s_inst2", L (Tp) }, { "s_oct2", 1 }, { "s_mix2", -6 }, { "s_inst3", L (Tb) }, { "s_oct3", -1 }, { "s_mix3", -4 } }),
        make ("Brass", "Cimmerian Horns", Hn, Cavern, { { "s_drive", 0.62f }, { "s_vibrato", 0.2f }, { "s_inst2", L (Tu) }, { "s_oct2", -1 }, { "s_mix2", -5 } }),
        make ("Brass", "Stabbing Brass", Tb, DryStudio, { { "s_marcato", 0.9f }, { "s_release", 0.25f }, { "s_inst2", L (Tp) }, { "s_oct2", 1 }, { "s_mix2", -4 } }),
        make ("Brass", "Swelling Horns", Hn, BronzeHall, { { "s_attack", 0.78f }, { "s_release", 0.7f }, { "s_inst2", L (Hn) }, { "s_oct2", -1 }, { "s_mix2", -3 } }),
        make ("Brass", "Bass Trombone", Tb, BronzeHall, { { "s_oct1", -1 }, { "s_drive", 0.6f }, { "s_level", 1 } }),
        make ("Brass", "Brass Ostinato", Hn, DryStudio, { { "s_attack", 0.3f }, { "s_release", 0.3f }, { "s_marcato", 0.7f }, { "s_inst2", L (Tb) }, { "s_oct2", -1 }, { "s_mix2", -3 } }),
        make ("Brass", "Victory Trumpets", Tp, BronzeHall, { { "s_bright", 0.7f }, { "s_marcato", 0.7f }, { "s_inst2", L (Tp) }, { "s_oct2", 0 }, { "s_mix2", -2 }, { "s_inst3", L (Hn) }, { "s_oct3", -1 }, { "s_mix3", -4 } }),
        make ("Brass", "Ash Horns", Hn, Cavern, { { "s_bright", 0.32f }, { "s_drive", 0.55f }, { "s_hallMix", 0.4f }, { "s_attack", 0.6f } }),
        // ---------------- Strings (more)
        make ("Strings", "Galloping Strings", Lo, ForgedSteel, { { "s_attack", 0.2f }, { "s_release", 0.3f }, { "s_marcato", 0.75f }, { "s_inst2", L (Hi) }, { "s_oct2", 1 }, { "s_mix2", -4 } }),
        make ("Strings", "Sorrow Strings", Hi, Tender, { { "s_attack", 0.7f }, { "s_release", 0.7f }, { "s_vibrato", 0.6f }, { "s_bright", 0.38f } }),
        make ("Strings", "Cello Lament", Lo, Tender, { { "s_attack", 0.6f }, { "s_vibrato", 0.62f }, { "s_ensemble", 0.25f } }),
        make ("Strings", "Viola Ostinato", Lo, DryStudio, { { "s_oct1", 1 }, { "s_attack", 0.25f }, { "s_release", 0.3f } }),
        make ("Strings", "Spiccato Army", Hi, ForgedSteel, { { "s_attack", 0.15f }, { "s_release", 0.2f }, { "s_marcato", 0.8f }, { "s_inst2", L (Lo) }, { "s_oct2", -1 }, { "s_mix2", -2 } }),
        make ("Strings", "Tremolo Dread", Lo, Cavern, { { "s_ensemble", 0.85f }, { "s_attack", 0.45f }, { "s_vibrato", 0.75f }, { "s_inst2", L (Hi) }, { "s_oct2", 1 }, { "s_mix2", -6 } }),
        make ("Strings", "Silver Violins", Hi, BronzeHall, { { "s_bright", 0.66f }, { "s_attack", 0.5f } }),
        make ("Strings", "Dark Contrabass", Lo, Cavern, { { "s_bright", 0.3f }, { "s_attack", 0.45f }, { "s_inst2", L (Lo) }, { "s_oct2", -1 }, { "s_mix2", -2 } }),
        make ("Strings", "Heroic Strings", Hi, BronzeHall, { { "s_attack", 0.4f }, { "s_bright", 0.58f }, { "s_inst2", L (Lo) }, { "s_oct2", -1 }, { "s_mix2", -2 }, { "s_inst3", L (Hn) }, { "s_oct3", -1 }, { "s_mix3", -6 } }),
        make ("Strings", "Octave Strings", Hi, BronzeHall, { { "s_inst2", L (Hi) }, { "s_oct2", -1 }, { "s_mix2", -2 }, { "s_inst3", L (Lo) }, { "s_oct3", -2 }, { "s_mix3", -5 } }),
        make ("Strings", "Frozen Strings", Hi, Cavern, { { "s_bright", 0.3f }, { "s_vibrato", 0.2f }, { "s_attack", 0.75f }, { "s_release", 0.75f } }),
        make ("Strings", "Marching Strings", Lo, BronzeHall, { { "s_marcato", 0.68f }, { "s_attack", 0.3f }, { "s_inst2", L (Hi) }, { "s_oct2", 0 }, { "s_mix2", -3 } }),
        make ("Strings", "Chamber Strings", Hi, DryStudio, { { "s_ensemble", 0.25f }, { "s_width", 0.7f }, { "s_inst2", L (Lo) }, { "s_oct2", -1 }, { "s_mix2", -4 } }),
        make ("Strings", "Blood Oath Strings", Hi, Tender, { { "s_vibrato", 0.65f }, { "s_attack", 0.55f }, { "s_drive", 0.55f }, { "s_inst2", L (Lo) }, { "s_oct2", -1 }, { "s_mix2", -3 } }),
        make ("Strings", "Rushing Strings", Hi, ForgedSteel, { { "s_attack", 0.18f }, { "s_release", 0.25f }, { "s_bright", 0.62f }, { "s_marcato", 0.7f } }),
        make ("Strings", "Strings & Choir", Hi, BronzeHall, { { "s_attack", 0.55f }, { "s_inst2", L (Ch) }, { "s_oct2", 0 }, { "s_mix2", -5 } }),
        make ("Strings", "Iron Cellos", Lo, ForgedSteel, { { "s_drive", 0.72f }, { "s_marcato", 0.78f }, { "s_attack", 0.25f } }),
        make ("Strings", "Wide Strings", Hi, BronzeHall, { { "s_width", 1.4f }, { "s_hallMix", 0.36f }, { "s_inst2", L (Lo) }, { "s_oct2", -1 }, { "s_mix2", -2 } }),
        // ---------------- Percussion (more)
        make ("Percussion", "Timpani Thunder", Ti, Cavern, { { "s_drive", 0.62f }, { "s_inst2", L (Ti) }, { "s_oct2", -1 }, { "s_mix2", -3 } }),
        make ("Percussion", "Dry Timpani", Ti, DryStudio, { { "s_marcato", 0.7f }, { "s_release", 0.3f } }),
        make ("Percussion", "Forge Hammers", Pc, ForgedSteel, { { "s_marcato", 0.85f }, { "s_drive", 0.7f }, { "s_inst2", L (Ti) }, { "s_oct2", 0 }, { "s_mix2", -6 } }),
        make ("Percussion", "War Drums of Kush", Pc, BronzeHall, { { "s_marcato", 0.75f }, { "s_inst2", L (Pc) }, { "s_oct2", -1 }, { "s_mix2", -3 } }),
        make ("Percussion", "Cavern Drums", Pc, Cavern, { { "s_hallMix", 0.45f }, { "s_marcato", 0.6f } }),
        make ("Percussion", "Timpani & Low Brass", Ti, BronzeHall, { { "s_inst2", L (Tb) }, { "s_oct2", -1 }, { "s_mix2", -5 } }),
        make ("Percussion", "Timpani & Strings", Ti, BronzeHall, { { "s_attack", 0.35f }, { "s_inst2", L (Lo) }, { "s_oct2", 0 }, { "s_mix2", -4 } }),
        make ("Percussion", "Ritual Drums", Pc, Tender, { { "s_marcato", 0.5f }, { "s_bright", 0.35f } }),
        make ("Percussion", "Siege Engines", Ti, ForgedSteel, { { "s_drive", 0.8f }, { "s_marcato", 0.85f }, { "s_inst2", L (Pc) }, { "s_oct2", -1 }, { "s_mix2", -2 }, { "s_inst3", L (Tu) }, { "s_oct3", -1 }, { "s_mix3", -8 } }),
        make ("Percussion", "Distant Thunder", Ti, Cavern, { { "s_bright", 0.28f }, { "s_hallMix", 0.5f }, { "s_level", -5 } }),
        // ---------------- Choir (more)
        make ("Choir", "Warrior Chant", Ch, ForgedSteel, { { "s_marcato", 0.8f }, { "s_drive", 0.6f }, { "s_attack", 0.3f } }),
        make ("Choir", "Monks of Set", Ch, Cavern, { { "s_oct1", -1 }, { "s_bright", 0.3f }, { "s_attack", 0.6f } }),
        make ("Choir", "Valkyrie Voices", Ch, BronzeHall, { { "s_oct1", 1 }, { "s_bright", 0.62f }, { "s_vibrato", 0.6f } }),
        make ("Choir", "Choir of the Fallen", Ch, Cavern, { { "s_attack", 0.72f }, { "s_release", 0.75f }, { "s_inst2", L (Lo) }, { "s_oct2", -1 }, { "s_mix2", -6 } }),
        make ("Choir", "Hymn of Crom", Ch, BronzeHall, { { "s_attack", 0.55f }, { "s_marcato", 0.45f }, { "s_inst2", L (Hn) }, { "s_oct2", -1 }, { "s_mix2", -5 } }),
        make ("Choir", "Whispered Choir", Ch, Tender, { { "s_bright", 0.28f }, { "s_attack", 0.75f }, { "s_level", -5 } }),
        make ("Choir", "Choir & Horns", Ch, BronzeHall, { { "s_inst2", L (Hn) }, { "s_oct2", 0 }, { "s_mix2", -3 } }),
        make ("Choir", "Choir & Timpani", Ch, BronzeHall, { { "s_marcato", 0.6f }, { "s_inst2", L (Ti) }, { "s_oct2", -1 }, { "s_mix2", -4 } }),
        make ("Choir", "Grand Choir", Ch, BronzeHall, { { "s_ensemble", 0.75f }, { "s_inst2", L (Ch) }, { "s_oct2", -1 }, { "s_mix2", -2 }, { "s_inst3", L (Ch) }, { "s_oct3", 1 }, { "s_mix3", -6 } }),
        make ("Choir", "Shouting Horde", Ch, ForgedSteel, { { "s_marcato", 0.9f }, { "s_drive", 0.75f }, { "s_bright", 0.6f }, { "s_inst2", L (Ch) }, { "s_oct2", -1 }, { "s_mix2", -1 } }),
        make ("Choir", "Temple Choir", Ch, Cavern, { { "s_attack", 0.6f }, { "s_inst2", L (Ob) }, { "s_oct2", 1 }, { "s_mix2", -9 } }),
        make ("Choir", "Lament Choir", Ch, Tender, { { "s_attack", 0.7f }, { "s_vibrato", 0.55f }, { "s_inst2", L (Hi) }, { "s_oct2", 0 }, { "s_mix2", -6 } }),
        make ("Choir", "Low Drone Choir", Ch, Cavern, { { "s_oct1", -1 }, { "s_attack", 0.8f }, { "s_release", 0.8f }, { "s_marcato", 0.25f } }),
        make ("Choir", "Choir & Strings", Ch, BronzeHall, { { "s_inst2", L (Hi) }, { "s_oct2", 0 }, { "s_mix2", -4 }, { "s_inst3", L (Lo) }, { "s_oct3", -1 }, { "s_mix3", -5 } }),
        make ("Choir", "Battle Hymn", Ch, ForgedSteel, { { "s_marcato", 0.75f }, { "s_inst2", L (Tb) }, { "s_oct2", -1 }, { "s_mix2", -3 }, { "s_inst3", L (Ti) }, { "s_oct3", -1 }, { "s_mix3", -6 } }),
        make ("Choir", "Eclipse Voices", Ch, Cavern, { { "s_bright", 0.4f }, { "s_attack", 0.7f }, { "s_inst2", L (Fl) }, { "s_oct2", 1 }, { "s_mix2", -10 } }),
        // ---------------- Woodwinds (more)
        make ("Woodwinds", "Shepherd Flute", Fl, Tender, { { "s_vibrato", 0.62f }, { "s_ensemble", 0.15f } }),
        make ("Woodwinds", "Low Flute", Fl, Cavern, { { "s_oct1", -1 }, { "s_bright", 0.35f }, { "s_level", 4 } }),
        make ("Woodwinds", "Oboe Lament", Ob, Cavern, { { "s_vibrato", 0.65f }, { "s_attack", 0.55f } }),
        make ("Woodwinds", "Desert Oboe", Ob, DryStudio, { { "s_bright", 0.62f }, { "s_vibrato", 0.7f }, { "s_drive", 0.55f } }),
        make ("Woodwinds", "Flute & Oboe", Fl, Tender, { { "s_inst2", L (Ob) }, { "s_oct2", 0 }, { "s_mix2", -3 } }),
        make ("Woodwinds", "Flute & Harp Strings", Fl, Tender, { { "s_attack", 0.4f }, { "s_inst2", L (Hi) }, { "s_oct2", -1 }, { "s_mix2", -7 } }),
        make ("Woodwinds", "Reed Ensemble", Ob, BronzeHall, { { "s_ensemble", 0.7f }, { "s_inst2", L (Ob) }, { "s_oct2", -1 }, { "s_mix2", -3 }, { "s_inst3", L (Fl) }, { "s_oct3", 1 }, { "s_mix3", -6 } }),
        make ("Woodwinds", "Wind over the Steppe", Fl, Cavern, { { "s_attack", 0.65f }, { "s_hallMix", 0.42f }, { "s_inst2", L (Fl) }, { "s_oct2", 1 }, { "s_mix2", -8 } }),
        make ("Woodwinds", "Nomad Pipes", Fl, DryStudio, { { "s_vibrato", 0.4f }, { "s_marcato", 0.6f }, { "s_inst2", L (Ob) }, { "s_oct2", -1 }, { "s_mix2", -6 } }),
        make ("Woodwinds", "Oboe & Horn", Ob, BronzeHall, { { "s_inst2", L (Hn) }, { "s_oct2", -1 }, { "s_mix2", -5 } }),
        make ("Woodwinds", "Piccolo Call", Fl, BronzeHall, { { "s_oct1", 1 }, { "s_bright", 0.6f }, { "s_marcato", 0.65f }, { "s_level", -1 } }),
        make ("Woodwinds", "Twilight Woodwinds", Fl, Tender, { { "s_attack", 0.55f }, { "s_release", 0.65f }, { "s_inst2", L (Ob) }, { "s_oct2", -1 }, { "s_mix2", -4 }, { "s_inst3", L (Lo) }, { "s_oct3", -1 }, { "s_mix3", -8 } }),
        make ("Woodwinds", "Mourning Oboe", Ob, Tender, { { "s_attack", 0.6f }, { "s_bright", 0.36f }, { "s_inst2", L (Lo) }, { "s_oct2", -1 }, { "s_mix2", -8 } }),
        make ("Woodwinds", "Hunting Flutes", Fl, BronzeHall, { { "s_marcato", 0.7f }, { "s_attack", 0.3f }, { "s_inst2", L (Fl) }, { "s_oct2", -1 }, { "s_mix2", -3 } }),
        make ("Woodwinds", "Snake Charmer", Ob, DryStudio, { { "s_vibrato", 0.8f }, { "s_bright", 0.66f }, { "s_ensemble", 0.1f } }),
        make ("Woodwinds", "Woodwind Choir", Ob, BronzeHall, { { "s_inst2", L (Fl) }, { "s_oct2", 1 }, { "s_mix2", -4 }, { "s_inst3", L (Ch) }, { "s_oct3", -1 }, { "s_mix3", -8 } }),
        // ---------------- Tutti (more)
        make ("Tutti", "Battle of Kings", Hn, ForgedSteel, { { "s_marcato", 0.78f }, { "s_inst2", L (Hi) }, { "s_oct2", 0 }, { "s_mix2", -3 }, { "s_inst3", L (Ti) }, { "s_oct3", -1 }, { "s_mix3", -3 } }),
        make ("Tutti", "Full Orchestra", Hi, BronzeHall, { { "s_inst2", L (Hn) }, { "s_oct2", -1 }, { "s_mix2", -2 }, { "s_inst3", L (Lo) }, { "s_oct3", -1 }, { "s_mix3", -3 } }),
        make ("Tutti", "Wrath of Crom", Tb, ForgedSteel, { { "s_marcato", 0.85f }, { "s_drive", 0.72f }, { "s_inst2", L (Ch) }, { "s_oct2", 1 }, { "s_mix2", -3 }, { "s_inst3", L (Ti) }, { "s_oct3", -1 }, { "s_mix3", -3 } }),
        make ("Tutti", "Hyborian Dawn", Hi, BronzeHall, { { "s_attack", 0.6f }, { "s_inst2", L (Hn) }, { "s_oct2", 0 }, { "s_mix2", -4 }, { "s_inst3", L (Fl) }, { "s_oct3", 1 }, { "s_mix3", -8 } }),
        make ("Tutti", "Doomsday", Tu, Cavern, { { "s_drive", 0.7f }, { "s_attack", 0.5f }, { "s_inst2", L (Ch) }, { "s_oct2", 1 }, { "s_mix2", -3 }, { "s_inst3", L (Ti) }, { "s_oct3", 0 }, { "s_mix3", -3 } }),
        make ("Tutti", "Charge!", Tp, ForgedSteel, { { "s_marcato", 0.9f }, { "s_bright", 0.68f }, { "s_inst2", L (Hi) }, { "s_oct2", 0 }, { "s_mix2", -2 }, { "s_inst3", L (Lo) }, { "s_oct3", -1 }, { "s_mix3", -3 } }),
        make ("Tutti", "Pyre of Heroes", Ch, Cavern, { { "s_attack", 0.62f }, { "s_inst2", L (Hn) }, { "s_oct2", -1 }, { "s_mix2", -3 }, { "s_inst3", L (Lo) }, { "s_oct3", -1 }, { "s_mix3", -4 } }),
        make ("Tutti", "Steel Avalanche", Hn, ForgedSteel, { { "s_drive", 0.8f }, { "s_marcato", 0.85f }, { "s_inst2", L (Tb) }, { "s_oct2", -1 }, { "s_mix2", -1 }, { "s_inst3", L (Pc) }, { "s_oct3", -1 }, { "s_mix3", -6 } }),
        make ("Tutti", "Ancient Kingdom", Hn, BronzeHall, { { "s_inst2", L (Ob) }, { "s_oct2", 1 }, { "s_mix2", -7 }, { "s_inst3", L (Lo) }, { "s_oct3", -1 }, { "s_mix3", -4 } }),
        make ("Tutti", "Last Stand", Hi, Cavern, { { "s_attack", 0.5f }, { "s_vibrato", 0.6f }, { "s_inst2", L (Ch) }, { "s_oct2", 0 }, { "s_mix2", -2 }, { "s_inst3", L (Tb) }, { "s_oct3", -1 }, { "s_mix3", -3 } }),
        make ("Tutti", "Strings & Brass", Hi, BronzeHall, { { "s_inst2", L (Tb) }, { "s_oct2", -1 }, { "s_mix2", -2 } }),
        make ("Tutti", "Thunder Unison", Lo, ForgedSteel, { { "s_marcato", 0.8f }, { "s_inst2", L (Hn) }, { "s_oct2", 0 }, { "s_mix2", -2 }, { "s_inst3", L (Ti) }, { "s_oct3", -1 }, { "s_mix3", -2 } }),
        make ("Tutti", "Gods of Steel", Tp, BronzeHall, { { "s_bright", 0.6f }, { "s_inst2", L (Ch) }, { "s_oct2", 0 }, { "s_mix2", -3 }, { "s_inst3", L (Tu) }, { "s_oct3", -2 }, { "s_mix3", -5 } }),
        make ("Tutti", "Legion March", Tb, DryStudio, { { "s_marcato", 0.7f }, { "s_inst2", L (Lo) }, { "s_oct2", 0 }, { "s_mix2", -2 }, { "s_inst3", L (Pc) }, { "s_oct3", -1 }, { "s_mix3", -8 } }),
        make ("Tutti", "Black Lotus", Ch, Cavern, { { "s_attack", 0.6f }, { "s_vibrato", 0.6f }, { "s_inst2", L (Ob) }, { "s_oct2", 0 }, { "s_mix2", -6 }, { "s_inst3", L (Lo) }, { "s_oct3", -1 }, { "s_mix3", -5 } }),
        make ("Tutti", "Triumphal Entry", Tp, BronzeHall, { { "s_marcato", 0.7f }, { "s_inst2", L (Hn) }, { "s_oct2", -1 }, { "s_mix2", -2 }, { "s_inst3", L (Hi) }, { "s_oct3", 0 }, { "s_mix3", -4 } }),
        // ---------------- Low End (more)
        make ("Low End", "War Bass", Lo, ForgedSteel, { { "s_oct1", -1 }, { "s_drive", 0.7f }, { "s_attack", 0.25f }, { "s_inst2", L (Tu) }, { "s_oct2", 0 }, { "s_mix2", -4 } }),
        make ("Low End", "Tuba Bass", Tu, BronzeHall, { { "s_attack", 0.35f } }),
        make ("Low End", "Contrabass Pizz", Lo, DryStudio, { { "s_oct1", -1 }, { "s_attack", 0.1f }, { "s_release", 0.2f }, { "s_marcato", 0.8f } }),
        make ("Low End", "Trombone Bass", Tb, BronzeHall, { { "s_oct1", -1 }, { "s_attack", 0.35f }, { "s_level", 1 } }),
        make ("Low End", "Doom Bass", Tu, Cavern, { { "s_oct1", -1 }, { "s_drive", 0.72f }, { "s_bright", 0.3f }, { "s_inst2", L (Lo) }, { "s_oct2", 0 }, { "s_mix2", -3 } }),
        make ("Low End", "Timpani Bass", Ti, BronzeHall, { { "s_inst2", L (Lo) }, { "s_oct2", 0 }, { "s_mix2", -5 } }),
        make ("Low End", "Iron Bass", Lo, ForgedSteel, { { "s_drive", 0.78f }, { "s_marcato", 0.75f }, { "s_inst2", L (Tb) }, { "s_oct2", 0 }, { "s_mix2", -5 } }),
        make ("Low End", "Cavern Bass", Lo, Cavern, { { "s_oct1", -1 }, { "s_bright", 0.28f }, { "s_attack", 0.45f } }),
        make ("Low End", "Soft Low Strings", Lo, Tender, { { "s_attack", 0.55f }, { "s_bright", 0.35f } }),
        make ("Low End", "Low Brass Bass", Tb, BronzeHall, { { "s_attack", 0.35f }, { "s_inst2", L (Tu) }, { "s_oct2", -1 }, { "s_mix2", -3 } }),
        make ("Low End", "Choir Bass", Ch, Cavern, { { "s_oct1", -1 }, { "s_attack", 0.5f }, { "s_inst2", L (Lo) }, { "s_oct2", -1 }, { "s_mix2", -4 } }),
        make ("Low End", "Stomping Bass", Lo, DryStudio, { { "s_marcato", 0.85f }, { "s_attack", 0.15f }, { "s_inst2", L (Ti) }, { "s_oct2", 0 }, { "s_mix2", -4 } }),
        make ("Low End", "Low Reed", Ob, DryStudio, { { "s_oct1", -2 }, { "s_bright", 0.32f }, { "s_attack", 0.3f } }),
        make ("Low End", "Earthquake", Tu, ForgedSteel, { { "s_drive", 0.8f }, { "s_inst2", L (Ti) }, { "s_oct2", 0 }, { "s_mix2", -3 }, { "s_inst3", L (Lo) }, { "s_oct3", -1 }, { "s_mix3", -4 } }),
        // ---------------- Atmosphere (more)
        make ("Atmosphere", "Mist over Cimmeria", Hi, Cavern, { { "s_attack", 0.85f }, { "s_release", 0.85f }, { "s_bright", 0.3f }, { "s_inst2", L (Ch) }, { "s_oct2", 0 }, { "s_mix2", -6 } }),
        make ("Atmosphere", "Tomb of Kings", Ch, Cavern, { { "s_attack", 0.9f }, { "s_release", 0.9f }, { "s_inst2", L (Lo) }, { "s_oct2", -1 }, { "s_mix2", -5 } }),
        make ("Atmosphere", "Frozen Wastes", Fl, Cavern, { { "s_attack", 0.8f }, { "s_bright", 0.28f }, { "s_hallMix", 0.5f }, { "s_inst2", L (Hi) }, { "s_oct2", 0 }, { "s_mix2", -6 }, { "s_level", 1 } }),
        make ("Atmosphere", "Ember Glow", Hn, Tender, { { "s_attack", 0.85f }, { "s_bright", 0.3f }, { "s_release", 0.8f }, { "s_inst2", L (Hi) }, { "s_oct2", 0 }, { "s_mix2", -6 } }),
        make ("Atmosphere", "Night Before Battle", Lo, Cavern, { { "s_attack", 0.8f }, { "s_vibrato", 0.3f }, { "s_inst2", L (Hn) }, { "s_oct2", 0 }, { "s_mix2", -6 } }),
        make ("Atmosphere", "Sorcerer Drone", Ch, Cavern, { { "s_oct1", -1 }, { "s_attack", 0.9f }, { "s_drive", 0.6f }, { "s_inst2", L (Tu) }, { "s_oct2", -1 }, { "s_mix2", -6 } }),
        make ("Atmosphere", "Ruined Temple", Ob, Cavern, { { "s_attack", 0.7f }, { "s_hallMix", 0.5f }, { "s_inst2", L (Ch) }, { "s_oct2", -1 }, { "s_mix2", -5 } }),
        make ("Atmosphere", "Dawn on the Battlefield", Hi, BronzeHall, { { "s_attack", 0.85f }, { "s_release", 0.8f }, { "s_inst2", L (Fl) }, { "s_oct2", 1 }, { "s_mix2", -8 }, { "s_inst3", L (Hn) }, { "s_oct3", -1 }, { "s_mix3", -7 } }),
        make ("Atmosphere", "Shadow Realm", Lo, Cavern, { { "s_attack", 0.9f }, { "s_bright", 0.25f }, { "s_inst2", L (Ch) }, { "s_oct2", -1 }, { "s_mix2", -4 } }),
        make ("Atmosphere", "Sacred Grove", Fl, Tender, { { "s_attack", 0.7f }, { "s_release", 0.75f }, { "s_inst2", L (Ch) }, { "s_oct2", 0 }, { "s_mix2", -6 } }),
        make ("Atmosphere", "Smoke & Ash", Hn, Cavern, { { "s_attack", 0.85f }, { "s_bright", 0.28f }, { "s_drive", 0.55f }, { "s_inst2", L (Lo) }, { "s_oct2", -1 }, { "s_mix2", -4 } }),
        make ("Atmosphere", "Endless Horizon", Hi, BronzeHall, { { "s_attack", 0.9f }, { "s_release", 0.9f }, { "s_width", 1.4f }, { "s_inst2", L (Hi) }, { "s_oct2", 1 }, { "s_mix2", -7 }, { "s_inst3", L (Lo) }, { "s_oct3", -1 }, { "s_mix3", -6 } }),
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
