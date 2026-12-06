#pragma once

#include "rubblesim/sim/Contact.h"
#include "rubblesim/sim/Object.h"

#include <cstddef>
#include <span>

namespace rubblesim {

// Objects don't rotate in RubbleSim, so a box hanging over an edge with its
// centre beyond the support would balance there forever. A real box would tip
// off. This stands in for tipping: an awake object whose centre isn't above
// the area it rests on (the rectangle around all the contacts under it) is
// moved sideways, away from that area, at `speed` m/s until it slides off and
// falls. Objects on the floor are always supported. It isn't moved into a
// neighbour at its side: it leans on it instead.
//
// `contacts` are this step's contacts. Returns how many objects were moved.
std::size_t nudgeUnsupported(std::span<Object> objects,
                             std::span<const Contact> contacts,
                             float floorHeight, float speed, float timestep);

} // namespace rubblesim
