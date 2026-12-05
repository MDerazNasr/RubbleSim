#include "rubblesim/rendering/DebugOverlays.h"

#include <doctest/doctest.h>

#include <glm/geometric.hpp>

#include <set>
#include <vector>

using rubblesim::DebugLines;
using rubblesim::Object;
namespace debugColor = rubblesim::debugColor;

TEST_CASE("A box is its 12 edges, each one side long along one axis") {
  DebugLines lines;
  rubblesim::addBox(lines, {{0, 0, 0}, {1, 2, 3}}, {1, 1, 1});
  REQUIRE(lines.lineCount() == 12);
  const auto &v = lines.data();
  int alongAxis[3] = {0, 0, 0};
  std::set<std::vector<float>> corners;
  for (std::size_t i = 0; i < v.size(); i += 2) {
    const glm::vec3 edge = v[i + 1].position - v[i].position;
    // Exactly one coordinate changes, by the box's full size on that axis.
    int changed = 0;
    for (int axis = 0; axis < 3; ++axis) {
      if (edge[axis] != 0.0F) {
        ++changed;
        ++alongAxis[axis];
        CHECK(edge[axis] == glm::vec3(1, 2, 3)[axis]);
      }
    }
    CHECK(changed == 1);
    for (const auto &end : {v[i].position, v[i + 1].position}) {
      corners.insert({end.x, end.y, end.z});
    }
  }
  // Four edges along each axis, meeting at the 8 corners.
  CHECK(alongAxis[0] == 4);
  CHECK(alongAxis[1] == 4);
  CHECK(alongAxis[2] == 4);
  CHECK(corners.size() == 8);
}

TEST_CASE("Each state has its own colour") {
  Object loose;
  CHECK(rubblesim::stateColor(loose) == debugColor::kAwake);
  loose.isSleeping = true;
  CHECK(rubblesim::stateColor(loose) == debugColor::kAsleep);
  Object wall;
  wall.isStatic = true;
  CHECK(rubblesim::stateColor(wall) == debugColor::kStatic);
  Object blade;
  blade.isKinematic = true;
  CHECK(rubblesim::stateColor(blade) == debugColor::kPusher);
  // All four can be told apart.
  const std::set<std::vector<float>> distinct{
      {debugColor::kStatic.x, debugColor::kStatic.y, debugColor::kStatic.z},
      {debugColor::kPusher.x, debugColor::kPusher.y, debugColor::kPusher.z},
      {debugColor::kAwake.x, debugColor::kAwake.y, debugColor::kAwake.z},
      {debugColor::kAsleep.x, debugColor::kAsleep.y, debugColor::kAsleep.z}};
  CHECK(distinct.size() == 4);
}

TEST_CASE("Bounds draw one box per object, around its bounds, in its colour") {
  std::vector<Object> objects(2);
  objects[0].bounds = {{-1, 0, -1}, {1, 1, 1}};
  objects[1].bounds = {{2, 0, 2}, {3, 0.5F, 3}};
  objects[1].isSleeping = true;
  DebugLines lines;
  rubblesim::addBounds(lines, objects);
  REQUIRE(lines.lineCount() == 24);
  for (std::size_t i = 0; i < 24; ++i) {
    const auto &vertex = lines.data()[i];
    CHECK(vertex.color == debugColor::kAwake);
    CHECK(vertex.position.x >= -1.0F);
    CHECK(vertex.position.x <= 1.0F);
  }
  for (std::size_t i = 24; i < 48; ++i) {
    CHECK(lines.data()[i].color == debugColor::kAsleep);
    CHECK(lines.data()[i].position.x >= 2.0F);
  }
}
