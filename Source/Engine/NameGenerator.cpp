#include "NameGenerator.h"
#include "Generator.h"

namespace arp::NameGenerator
{
namespace
{
    // Every Bardbarian music style has its own song-name vocabulary, built around the style's
    // own title (Forge March, Wheel of Toil, Riders of Wrath, Steel Fanfare, Tender Oath,
    // Funeral Pyre, Hyborian Battle).
    struct Vocab { juce::StringArray nouns, adjectives, places; };

    const Vocab& vocab (int saga)
    {
        static const std::vector<Vocab> v {
            // Forge March
            { { "March", "Anvil", "Forge", "Hammer", "Muster", "Warband", "Iron Oath", "Smithy", "Tread" },
              { "Iron", "Bronze", "Hammered", "Ember", "Molten", "Tempered", "Soot-black", "Forged" },
              { "Iron Steppe", "Bronze Gate", "Smith's Hollow", "Ember Hills", "Anvil Rock", "Black Foundry" } },
            // Wheel of Toil
            { { "Wheel", "Toil", "Chains", "Grindstone", "Yoke", "Millstone", "Lash", "Labour" },
              { "Endless", "Grinding", "Bitter", "Weary", "Shackled", "Dust-choked", "Turning", "Slave-born" },
              { "Slave Pits", "Salt Mines", "Quarry", "Dust Plains", "Bone Mill", "Sunken Yard" } },
            // Riders of Wrath
            { { "Riders", "Wrath", "Chant", "Doom", "Serpent", "Dies Irae", "Omen", "Curse", "Sorcery" },
              { "Black", "Serpent", "Bloodmoon", "Cursed", "Shadowed", "Venom", "Howling", "Dread" },
              { "Serpent Tower", "Mountain of Power", "Dark Temple", "Bone Altar", "Ashen Road", "Crypt of Kings" } },
            // Steel Fanfare
            { { "Fanfare", "Steel", "Triumph", "Banners", "Crown", "Victory", "Herald", "Sword" },
              { "Golden", "Victorious", "Gleaming", "High", "Bright", "Kingly", "Shining", "Proud" },
              { "Bronze Gate", "High Citadel", "Sunlit Walls", "Kings' Road", "Eagle Peak", "Throne Hall" } },
            // Tender Oath
            { { "Oath", "Vow", "Memory", "Embers", "Farewell", "Promise", "Hearth", "Love Theme" },
              { "Tender", "Quiet", "Last", "Distant", "Fading", "Sworn", "Gentle", "Lonely" },
              { "Willow Shore", "Northern Hearth", "Shepherd's Hill", "Moonlit Ford", "Old Mill", "Snowfield" } },
            // Funeral Pyre
            { { "Pyre", "Requiem", "Ashes", "Barrow", "Dirge", "Elegy", "Lament", "Vigil", "Burial" },
              { "Funeral", "Mourning", "Smouldering", "Grey", "Fallen", "Ashen", "Silent", "Sorrowful" },
              { "Burial Mound", "Cairn Fields", "Stone Circle", "Frozen Lake", "Hall of the Dead", "Grey Shore" } },
            // Hyborian Battle
            { { "Battle", "Clash", "Raid", "Onslaught", "Charge", "Siege", "Skirmish", "Ambush", "Slaughter" },
              { "Hyborian", "Savage", "Red", "Thundering", "Reckless", "Blood-soaked", "Wild", "Storm-born" },
              { "Border Kingdoms", "Burning Village", "Shield Wall", "Broken Bridge", "Red Plains", "Wolf Pass" } },
        };
        return v[(size_t) juce::jlimit (0, (int) v.size() - 1, saga)];
    }

    const juce::String& pick (const juce::StringArray& a, juce::Random& r) { return a.getReference (r.nextInt (a.size())); }
}

juce::String generate (const Clip& clip, juce::Random& rng)
{
    const auto& v = vocab (clip.saga);
    const juce::String song = Generator::sagaNames()[juce::jlimit (0, Generator::sagaNames().size() - 1, clip.saga)];
    switch (rng.nextInt (6))
    {
        case 0:  return song + " of the " + pick (v.places, rng);
        case 1:  return pick (v.nouns, rng) + " of the " + pick (v.adjectives, rng) + " " + pick (v.places, rng);
        case 2:  return pick (v.adjectives, rng) + " " + pick (v.nouns, rng);
        case 3:  return pick (v.places, rng) + " " + pick (v.nouns, rng);
        case 4:  return song + ": " + pick (v.adjectives, rng) + " " + pick (v.nouns, rng);
        default: return "The " + pick (v.adjectives, rng) + " " + pick (v.nouns, rng);
    }
}
} // namespace arp::NameGenerator
