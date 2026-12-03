#pragma once

#include "rubblesim/rendering/DrawItem.h"

#include <vector>

namespace rubblesim {

// A fixed scene to look at: a floor, four walls and one of each kind of object.
// Phase 2 replaces it with the simulated world.
std::vector<DrawItem> makeDemoScene();

} // namespace rubblesim
