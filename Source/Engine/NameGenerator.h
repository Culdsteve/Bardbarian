#pragma once
#include "Clip.h"

namespace arp::NameGenerator
{
    /** Builds an evocative fantasy name whose mood follows the clip's scale, tempo, register and mode. */
    juce::String generate (const Clip& clip, juce::Random& rng);
}
