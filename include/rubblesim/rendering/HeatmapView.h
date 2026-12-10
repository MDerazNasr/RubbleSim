#pragma once

#include "rubblesim/rendering/Image.h"
#include "rubblesim/sim/ContactHeatmap.h"

namespace rubblesim {

// The heat colour for a share from 0 to 1 (P9.6): black, through dark red,
// red, orange and yellow, to white, the classic "hot metal" ramp: brighter
// is more.
glm::u8vec4 heatColour(double share);

// The heatmap as a picture, one pixel per cell, north at the top (like the
// occupancy picture). Pushes vary by thousands of times (a crate resting
// for a second vs a shove), so the scale is logarithmic: each cell's share
// is log(1 + value / unit) / log(1 + largest / unit), with the unit a
// thousandth of the largest; empty cells are black.
Image heatmapImage(const ContactHeatmap &heatmap);

} // namespace rubblesim
