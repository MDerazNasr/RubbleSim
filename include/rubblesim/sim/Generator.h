#pragma once

#include "rubblesim/sim/Random.h"
#include "rubblesim/sim/Scenario.h"

#include <glm/vec2.hpp>
#include <glm/vec3.hpp>

#include <vector>

namespace rubblesim {

// The floor area an object covers, seen from above: an axis-aligned rectangle
// in x and z that contains it whatever its rotation.
struct Footprint {
  glm::vec2 min{0.0F, 0.0F};
  glm::vec2 max{0.0F, 0.0F};
};

Footprint footprintOf(const glm::vec3 &position,
                      const glm::vec3 &rotationRadians, const glm::vec3 &size);

bool overlaps(const Footprint &a, const Footprint &b, float gap);

// One random object of a rule's kind (crate, box, plank, pipe, rubble or
// barrier): its size, mass, colour and a random turn, standing on the floor at
// the origin.
ObjectSpec randomObject(const std::string &kind, Random &random);

// Places a rule's objects at random spots in its area, each fully inside the
// area and clear of everything in `occupied` (which grows as objects are
// placed). An object that finds no free spot in 50 tries is skipped; the
// result then has fewer than rule.count objects.
std::vector<ObjectSpec> generateObjects(const GenerationRule &rule,
                                        Random &random,
                                        std::vector<Footprint> &occupied);

} // namespace rubblesim
