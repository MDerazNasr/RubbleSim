#include "rubblesim/rendering/DrawParts.h"

#include <doctest/doctest.h>

#include <glm/geometric.hpp>
#include <glm/gtc/quaternion.hpp>

using rubblesim::DrawPart;
using rubblesim::drawParts;
using rubblesim::Shape;
using rubblesim::Transform;

namespace {

Transform at(const glm::vec3 &position, const glm::vec3 &scale) {
  Transform transform;
  transform.position = position;
  transform.scale = scale;
  return transform;
}

bool near(const glm::vec3 &a, const glm::vec3 &b) {
  return glm::distance(a, b) < 1e-5F;
}

} // namespace

TEST_CASE("Boxes, cylinders and balls are one scaled mesh each") {
  const Transform transform = at({1, 2, 3}, {0.4F, 0.5F, 0.6F});
  for (const Shape shape : {Shape::Box, Shape::Cylinder, Shape::Sphere}) {
    const std::vector<DrawPart> parts = drawParts(shape, transform);
    REQUIRE(parts.size() == 1);
    CHECK(parts[0].mesh == shape);
    CHECK(parts[0].transform.position == transform.position);
    CHECK(parts[0].transform.scale == transform.scale);
  }
}

// A capsule 0.2 across and 1.0 long: a 0.8 straight part and two balls of
// diameter 0.2, centred 0.4 above and below the middle. Together they reach
// exactly 0.5 each way: the full length.
TEST_CASE("An upright capsule is a cylinder with a ball at each end") {
  const std::vector<DrawPart> parts =
      drawParts(Shape::Capsule, at({0, 1, 0}, {0.2F, 1.0F, 0.2F}));
  REQUIRE(parts.size() == 3);
  CHECK(parts[0].mesh == Shape::Cylinder);
  CHECK(near(parts[0].transform.position, {0, 1, 0}));
  CHECK(near(parts[0].transform.scale, {0.2F, 0.8F, 0.2F}));
  CHECK(parts[1].mesh == Shape::Sphere);
  CHECK(parts[2].mesh == Shape::Sphere);
  CHECK(near(parts[1].transform.position, {0, 1.4F, 0}));
  CHECK(near(parts[2].transform.position, {0, 0.6F, 0}));
  for (int i = 1; i <= 2; ++i) {
    // Balls stay round: the same size every way, never stretched.
    CHECK(near(parts[i].transform.scale, glm::vec3(0.2F)));
  }
}

// Lying on its side (turned 90 degrees about z), the ends move with it: along
// x, not y. Every piece is turned the same way.
TEST_CASE("A turned capsule's ends follow its rotation") {
  Transform transform = at({0, 0.1F, 0}, {0.2F, 1.0F, 0.2F});
  transform.rotation =
      glm::angleAxis(glm::radians(90.0F), glm::vec3(0.0F, 0.0F, 1.0F));
  const std::vector<DrawPart> parts = drawParts(Shape::Capsule, transform);
  REQUIRE(parts.size() == 3);
  // Turning +y by 90 degrees about z points it along -x.
  CHECK(near(parts[1].transform.position, {-0.4F, 0.1F, 0}));
  CHECK(near(parts[2].transform.position, {0.4F, 0.1F, 0}));
  for (const DrawPart &part : parts) {
    CHECK(part.transform.rotation == transform.rotation);
  }
}

// No straight part: a cylinder of height 0 would be a flat disc and its
// normal matrix would divide by zero. Just one ball.
TEST_CASE("A capsule as long as it is wide is a single ball") {
  const std::vector<DrawPart> parts =
      drawParts(Shape::Capsule, at({0, 0.3F, 0}, glm::vec3(0.6F)));
  REQUIRE(parts.size() == 1);
  CHECK(parts[0].mesh == Shape::Sphere);
  CHECK(near(parts[0].transform.position, {0, 0.3F, 0}));
  CHECK(near(parts[0].transform.scale, glm::vec3(0.6F)));
}
