#include "rubblesim/rendering/DebugOverlays.h"

#include <doctest/doctest.h>

#include <glm/common.hpp>
#include <glm/geometric.hpp>

#include <cmath>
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

TEST_CASE("Normal arrows grow with the square root of the strength") {
  CHECK(rubblesim::normalArrowLength(0.0F) == doctest::Approx(0.05F));
  CHECK(rubblesim::normalArrowLength(-1.0F) == doctest::Approx(0.05F));
  // Resting 10 kg crate: 0.82 N s.
  CHECK(rubblesim::normalArrowLength(0.82F) ==
        doctest::Approx(0.05F + 0.1F * std::sqrt(0.82F)));
  // 100 times stronger, about 10 times the growth.
  CHECK(rubblesim::normalArrowLength(4.0F) - 0.05F ==
        doctest::Approx(10.0F * (rubblesim::normalArrowLength(0.04F) - 0.05F)));
  CHECK(rubblesim::normalArrowLength(1.0e6F) == doctest::Approx(1.0F));
}

TEST_CASE("An arrow is a shaft and a two-line head at the tip") {
  for (const glm::vec3 direction :
       {glm::vec3(0, 1, 0), glm::normalize(glm::vec3(1, 0.2F, -0.5F))}) {
    DebugLines lines;
    rubblesim::addArrow(lines, {1, 2, 3}, direction, 0.4F, {1, 0, 0},
                        rubblesim::DebugLayer::OnTop);
    const auto &v = lines.data(rubblesim::DebugLayer::OnTop);
    REQUIRE(v.size() == 6);
    const glm::vec3 tip = glm::vec3(1, 2, 3) + 0.4F * direction;
    CHECK(glm::distance(v[1].position, tip) < 1e-6F);
    for (const int end : {3, 5}) {
      CHECK(v[end - 1].position == v[1].position); // both start at the tip
      const glm::vec3 back = v[end].position - tip;
      // Back towards the start, a little to the side.
      CHECK(glm::dot(back, direction) < 0.0F);
      CHECK(glm::length(back) < 0.1F);
      CHECK(glm::length(glm::cross(back, direction)) > 0.0F);
    }
  }
}

TEST_CASE(
    "Each contact is a cross at its point and an arrow along its normal") {
  rubblesim::Contact contact;
  contact.point = {0.5F, 1.0F, 0.0F};
  contact.normal = {0.0F, 1.0F, 0.0F};
  contact.normalImpulse = 0.82F;
  const std::vector<rubblesim::Contact> contacts{contact, contact};
  DebugLines lines;
  rubblesim::addContacts(lines, contacts);
  // Seen through objects: nothing in the scene layer.
  CHECK(lines.data(rubblesim::DebugLayer::Scene).empty());
  const auto &v = lines.data(rubblesim::DebugLayer::OnTop);
  REQUIRE(v.size() == 2 * 2 * 6); // 2 contacts x 6 lines x 2 ends
  // The cross: three white lines centred on the point.
  for (int i = 0; i < 3; ++i) {
    CHECK(v[2 * i].color == debugColor::kContact);
    const glm::vec3 middle = 0.5F * (v[2 * i].position + v[2 * i + 1].position);
    CHECK(glm::distance(middle, contact.point) < 1e-6F);
  }
  // The shaft: orange, from the point up by the strength's length.
  CHECK(v[6].color == debugColor::kNormal);
  CHECK(v[6].position == contact.point);
  CHECK(v[7].position.y ==
        doctest::Approx(1.0F + rubblesim::normalArrowLength(0.82F)));
}

TEST_CASE("Moving objects get a velocity arrow; still ones get none") {
  Object moving;
  moving.transform.position = {1.0F, 2.0F, 3.0F};
  moving.velocity = {0.0F, -3.0F, 4.0F}; // 5 m/s
  Object asleep = moving;
  asleep.isSleeping = true;
  Object scenery = moving;
  scenery.isStatic = true;
  Object pusher = moving;
  pusher.isKinematic = true;
  pusher.velocity = {2.0F, 0.0F, 0.0F};
  Object creeping = moving;
  creeping.velocity = {0.005F, 0.0F, 0.0F}; // half a centimetre a second
  Object resting = moving;
  resting.velocity = {0.0F, 0.0F, 0.0F};
  const std::vector<Object> objects{moving, asleep,   scenery,
                                    pusher, creeping, resting};

  DebugLines lines;
  rubblesim::addVelocities(lines, objects);
  // On top, since the arrow starts inside the object.
  CHECK(lines.data(rubblesim::DebugLayer::Scene).empty());
  const auto &v = lines.data(rubblesim::DebugLayer::OnTop);
  REQUIRE(v.size() == 2 * 3 * 2); // the moving object and the pusher
  for (const auto &vertex : v) {
    CHECK(vertex.color == debugColor::kVelocity);
  }
  // From the centre to where it would be half a second from now.
  CHECK(v[0].position == moving.transform.position);
  const glm::vec3 tip = moving.transform.position +
                        moving.velocity * rubblesim::kVelocityArrowSeconds;
  CHECK(glm::distance(v[1].position, tip) < 1e-5F);
  // The pusher's: 2 m/s along x, 1 m long.
  CHECK(glm::distance(v[7].position, glm::vec3(2.0F, 2.0F, 3.0F)) < 1e-5F);
}

TEST_CASE("Velocity arrows have their own colour") {
  for (const glm::vec3 &other :
       {debugColor::kStatic, debugColor::kPusher, debugColor::kAwake,
        debugColor::kPair, debugColor::kAsleep, debugColor::kContact,
        debugColor::kNormal}) {
    CHECK(debugColor::kVelocity != other);
  }
}

TEST_CASE("Grid cells are cubes, yellow where objects share them") {
  const std::vector<rubblesim::SpatialHash::Cell> cells{{{0, 0, 0}, 1},
                                                        {{-1, 2, 0}, 3}};
  DebugLines lines;
  rubblesim::addGridCells(lines, cells, 0.5F);
  // In the scene layer: depth-tested like the bounds.
  CHECK(lines.data(rubblesim::DebugLayer::OnTop).empty());
  const auto &v = lines.data();
  REQUIRE(v.size() == 2 * 2 * 12); // two cubes of 12 edges
  glm::vec3 low(1e9F);
  glm::vec3 high(-1e9F);
  for (std::size_t i = 0; i < 24; ++i) {
    CHECK(v[i].color == debugColor::kCellAlone);
    low = glm::min(low, v[i].position);
    high = glm::max(high, v[i].position);
  }
  CHECK(low == glm::vec3(0.0F));
  CHECK(high == glm::vec3(0.5F));
  for (std::size_t i = 24; i < 48; ++i) {
    CHECK(v[i].color == debugColor::kCellShared);
  }
  CHECK(v[24].position.x >= -0.5F);
  CHECK(v[24].position.y >= 1.0F);

  // No grid (MuJoCo): nothing drawn.
  DebugLines none;
  rubblesim::addGridCells(none, cells, 0.0F);
  CHECK(none.lineCount() == 0);
}

TEST_CASE("The contact graph joins centres through the contact point") {
  Object wall;
  wall.isStatic = true;
  wall.transform.position = {5.0F, 0.5F, 0.0F};
  Object crate;
  crate.id = 1;
  crate.transform.position = {4.0F, 0.5F, 0.0F};
  Object barrel;
  barrel.id = 2;
  barrel.transform.position = {3.0F, 0.5F, 0.0F};
  const std::vector<Object> objects{wall, crate, barrel};
  rubblesim::Contact onWall;
  onWall.first = 0;
  onWall.second = 1;
  onWall.point = {4.5F, 0.5F, 0.0F};
  rubblesim::Contact crates = onWall;
  crates.first = 1;
  crates.second = 2;
  crates.point = {3.5F, 0.5F, 0.0F};
  rubblesim::Contact unknown = crates;
  unknown.second = 9; // no such object: skipped
  const std::vector<rubblesim::Contact> contacts{onWall, crates, unknown};

  DebugLines lines;
  rubblesim::addContactGraph(lines, objects, contacts);
  CHECK(lines.data(rubblesim::DebugLayer::Scene).empty());
  const auto &v = lines.data(rubblesim::DebugLayer::OnTop);
  // The wall's half is left out: crate to point, crate to point, barrel to
  // point.
  REQUIRE(v.size() == 3 * 2);
  for (const auto &vertex : v) {
    CHECK(vertex.color == debugColor::kPair);
  }
  CHECK(v[0].position == crate.transform.position);
  CHECK(v[1].position == onWall.point);
  CHECK(v[2].position == crate.transform.position);
  CHECK(v[3].position == crates.point);
  CHECK(v[4].position == barrel.transform.position);
  CHECK(v[5].position == crates.point);
}
