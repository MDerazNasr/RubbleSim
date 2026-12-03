#pragma once

#include "rubblesim/rendering/MeshData.h"

namespace rubblesim {

// Generates the meshes for every shape in RubbleSim, in code (no model files).
// Each shape is unit-sized and centred on the origin; a Transform scales and
// places it. These functions have no OpenGL dependency and live in
// rubblesim_core, so they are unit tested.

// A cube from -0.5 to +0.5 on every axis: 6 faces, each with its own 4 vertices
// and outward normal (24 vertices, 36 indices). Triangles wind
// counter-clockwise when seen from outside.
MeshData makeBox();

} // namespace rubblesim
