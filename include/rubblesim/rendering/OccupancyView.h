#pragma once

#include "rubblesim/rendering/DebugLines.h"
#include "rubblesim/rendering/Image.h"
#include "rubblesim/sim/Occupancy.h"

#include <glm/vec3.hpp>
#include <glm/vec4.hpp>

namespace rubblesim {

// Showing the floor map (P7.10): as a picture for the panel, and as squares
// drawn on the floor (overlay 9). No OpenGL here, so both are tested in the
// core.

// Each state's colour: free floor dark, occupied orange, the robot blue,
// cleared green, the same in the picture and on the floor.
glm::u8vec4 cellColour(CellState state);

// Which map to picture: now, or as it was at the baseline ("before").
enum class OccupancyMoment { Now, Start };

// One pixel per cell, seen from above with north (-z) at the top: column 0
// (lowest x) on the left, row 0 (lowest z) as the picture's top row.
Image occupancyImage(const OccupancyGrid &grid, OccupancyMoment moment);

// A square just above the floor for every cell that isn't free, inset a
// little so neighbours stay apart, in its state's colour; a cleared cell also
// gets a diagonal, so the cleared path stands out.
void addOccupancy(DebugLines &lines, const OccupancyGrid &grid);

// The outline of a path to clear (P7.11), a white rectangle just above the
// floor from `min` to `max` (x and z).
void addPathOutline(DebugLines &lines, glm::vec2 min, glm::vec2 max);

} // namespace rubblesim
