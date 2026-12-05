#include "rubblesim/rendering/DebugLines.h"

#include <doctest/doctest.h>

using rubblesim::DebugLines;

TEST_CASE("Each line is two vertices with its colour") {
  DebugLines lines;
  CHECK(lines.lineCount() == 0);
  lines.line({0, 0, 0}, {1, 2, 3}, {1, 0, 0});
  lines.line({4, 5, 6}, {7, 8, 9}, {0, 0, 1});
  REQUIRE(lines.lineCount() == 2);
  const auto &vertices = lines.data();
  REQUIRE(vertices.size() == 4);
  CHECK(vertices[0].position == glm::vec3(0, 0, 0));
  CHECK(vertices[1].position == glm::vec3(1, 2, 3));
  CHECK(vertices[2].position == glm::vec3(4, 5, 6));
  CHECK(vertices[3].position == glm::vec3(7, 8, 9));
  // Both ends of a line carry its colour, so it is drawn in one colour.
  CHECK(vertices[0].color == glm::vec3(1, 0, 0));
  CHECK(vertices[1].color == glm::vec3(1, 0, 0));
  CHECK(vertices[3].color == glm::vec3(0, 0, 1));
}

TEST_CASE("Clearing forgets the lines but keeps the memory") {
  DebugLines lines;
  for (int i = 0; i < 100; ++i) {
    lines.line({0, 0, 0}, {1, 1, 1}, {1, 1, 1});
  }
  const std::size_t room = lines.data().capacity();
  lines.clear();
  CHECK(lines.lineCount() == 0);
  CHECK(lines.data().capacity() == room); // no allocation next frame
}

TEST_CASE("The axes are three lines from their origin, red x, green y, "
          "blue z") {
  DebugLines lines;
  const glm::vec3 origin(1.0F, 0.5F, -2.0F);
  rubblesim::addAxes(lines, origin, 2.0F);
  REQUIRE(lines.lineCount() == 3);
  const auto &v = lines.data();
  for (int axis = 0; axis < 3; ++axis) {
    const auto &from = v[2 * axis];
    const auto &to = v[2 * axis + 1];
    CHECK(from.position == origin);
    glm::vec3 expected = origin;
    expected[axis] += 2.0F;
    CHECK(to.position == expected);
    // The axis's own colour channel is the strongest.
    for (int other = 0; other < 3; ++other) {
      if (other != axis) {
        CHECK(to.color[axis] > to.color[other]);
      }
    }
  }
}

TEST_CASE("Lines go into the layer asked for; clearing empties both") {
  DebugLines lines;
  lines.line({0, 0, 0}, {1, 0, 0}, {1, 1, 1});
  lines.line({0, 0, 0}, {0, 1, 0}, {1, 1, 1}, rubblesim::DebugLayer::OnTop);
  lines.line({0, 0, 0}, {0, 0, 1}, {1, 1, 1}, rubblesim::DebugLayer::OnTop);
  CHECK(lines.data(rubblesim::DebugLayer::Scene).size() == 2);
  CHECK(lines.data(rubblesim::DebugLayer::OnTop).size() == 4);
  CHECK(lines.lineCount() == 3);
  lines.clear();
  CHECK(lines.lineCount() == 0);
  CHECK(lines.data(rubblesim::DebugLayer::OnTop).empty());
}
