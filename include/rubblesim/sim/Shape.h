#pragma once

namespace rubblesim {

// The kinds of shape in RubbleSim. Every one collides as its bounding box (see
// docs/PLAN.md, "Physics model"); the shape decides how it is drawn.
enum class Shape { Box, Cylinder };

} // namespace rubblesim
