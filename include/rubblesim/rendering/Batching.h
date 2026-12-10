#pragma once

#include "rubblesim/rendering/DrawItem.h"
#include "rubblesim/sim/Shape.h"

#include <cstddef>
#include <cstdint>
#include <span>
#include <string>
#include <vector>

namespace rubblesim {

// One copy of a mesh in an instanced draw (P8.6): what the vertex shader
// reads per instance instead of from uniforms. Plain floats, laid out
// exactly as uploaded to the GPU (28 floats, 112 bytes).
struct InstanceData {
  float model[16];       // model matrix, column by column
  float normalMatrix[9]; // its normal matrix, column by column
  float color[3];        // the colour, or the tint when textured
  std::uint32_t maskId;  // object id + 1, for the ID mask (P9.4)
};
static_assert(sizeof(InstanceData) == 29 * sizeof(float),
              "InstanceData must be tightly packed for the GPU");

// Everything drawn with one instanced draw call: the same mesh, the same
// texture and the same tiling, many transforms and colours.
struct DrawBatch {
  Shape mesh = Shape::Box; // Box, Cylinder or Sphere
  std::string texture;     // empty: none
  float tileMetres = 0.0F;
  std::vector<InstanceData> instances;
};

// Groups the shapes of a frame into batches (P8.6), in the order each
// (mesh, texture, tiling) first appears, so the result is the same every
// frame; capsules are split into their parts first (drawParts). Flat
// pictures aren't batched: their indices are returned in `flat`, to be
// drawn one by one as before.
struct Batches {
  std::vector<DrawBatch> batches;
  std::vector<std::size_t> flat;
};
Batches batchItems(std::span<const DrawItem> items);

} // namespace rubblesim
