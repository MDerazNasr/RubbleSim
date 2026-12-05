#pragma once

#include "rubblesim/rendering/MeshData.h"

#include <glm/vec2.hpp>
#include <glm/vec3.hpp>

namespace rubblesim {

// Generates the meshes for every shape in RubbleSim, in code (no model files).
// Each shape is unit-sized and centred on the origin; a Transform scales and
// places it. These functions have no OpenGL dependency and live in
// rubblesim_core, so they are unit tested.
//
// Texture layouts (P7.2): where each part of a shape's surface finds its
// pixels in the object's picture, s across and t down from the top-left.
//
// Box, a 3 x 2 grid of squares, each face upright as seen from outside
// (side faces with +Y up; the top with the far side, -Z, up; the bottom
// with +Z up):
//
//     +--------+--------+--------+
//     | front  | right  |  back  |     front = +Z, right = +X, back = -Z
//     +--------+--------+--------+
//     |  left  |  top   | bottom |     left = -X, top = +Y, bottom = -Y
//     +--------+--------+--------+
//
// Cylinder: the top half of the picture wraps once round the side (s goes
// round from +X towards +Z; t from the top rim down); the bottom half holds
// the top cap (left square) and the bottom cap (right square), each seen
// from outside.
//
// Sphere: the whole picture wraps round like a world map (equirectangular):
// s is the longitude, t runs from the north pole (0) to the south pole (1).

// Which cell of the box layout a face's outward normal uses: (column, row).
glm::ivec2 boxFaceCell(const glm::vec3 &normal);

// A cube from -0.5 to +0.5 on every axis: 6 faces, each with its own 4 vertices
// and outward normal (24 vertices, 36 indices). Triangles wind
// counter-clockwise when seen from outside.
MeshData makeBox();

// A closed cylinder standing along Y: diameter 1, height 1. The round side is
// approximated by flat strips (segments, at least 3) but shaded smoothly; the
// end caps are flat. Triangles wind counter-clockwise when seen from outside.
MeshData makeCylinder(int segments);

// A ball of diameter 1 centred on the origin (a "UV sphere", like a globe):
// `rings` bands from pole to pole (at least 2) and `segments` slices around
// (at least 3). Every vertex's normal is its own direction from the centre,
// so it shades smoothly. Triangles wind counter-clockwise seen from outside.
MeshData makeSphere(int segments, int rings);

// A flat 1 x 1 square in the x-y plane, facing +Z (P7.6): pictures on
// walls and rugs on the floor. Its texture covers it whole, the picture's
// top-left at the square's top-left seen from the front.
MeshData makeQuad();

// A square grid of lines on the floor (y = 0), centred on the origin and one
// metre apart, reaching halfExtentMetres each way. Already in world space. The
// indices are pairs of line ends, so draw it with Mesh::drawLines().
MeshData makeFloorGrid(int halfExtentMetres);

} // namespace rubblesim
