#include "rubblesim/sim/Aabb.h"
#include "rubblesim/sim/Random.h"

#include <doctest/doctest.h>
#include <glm/common.hpp>
#include <glm/gtc/constants.hpp>
#include <glm/vec4.hpp>

using rubblesim::Aabb;
using rubblesim::aabbFromTransform;
using rubblesim::merge;
using rubblesim::overlaps;
using rubblesim::Transform;

namespace {

// A unit box with its lowest corner at `corner`.
Aabb unitBoxAt(glm::vec3 corner) { return {corner, corner + glm::vec3(1.0F)}; }

// Checks both orders: overlap must not depend on which box comes first.
bool overlapsBothWays(const Aabb &a, const Aabb &b) {
  const bool forward = overlaps(a, b);
  CHECK(overlaps(b, a) == forward);
  return forward;
}

void checkClose(const glm::vec3 &actual, const glm::vec3 &expected) {
  CHECK(actual.x == doctest::Approx(expected.x).epsilon(1e-5));
  CHECK(actual.y == doctest::Approx(expected.y).epsilon(1e-5));
  CHECK(actual.z == doctest::Approx(expected.z).epsilon(1e-5));
}

} // namespace

TEST_CASE("overlapping boxes overlap") {
  const Aabb a = unitBoxAt({0.0F, 0.0F, 0.0F});
  CHECK(overlapsBothWays(a, unitBoxAt({0.5F, 0.5F, 0.5F})));
  CHECK(overlapsBothWays(a, a));
  // One box entirely inside the other.
  CHECK(overlapsBothWays(a, {{0.25F, 0.25F, 0.25F}, {0.75F, 0.75F, 0.75F}}));
}

TEST_CASE("boxes separated on any one axis do not overlap") {
  const Aabb a = unitBoxAt({0.0F, 0.0F, 0.0F});
  // Each case overlaps on two axes and is apart on the third: one gap is
  // enough.
  CHECK_FALSE(overlapsBothWays(a, unitBoxAt({1.5F, 0.5F, 0.5F})));
  CHECK_FALSE(overlapsBothWays(a, unitBoxAt({0.5F, 1.5F, 0.5F})));
  CHECK_FALSE(overlapsBothWays(a, unitBoxAt({0.5F, 0.5F, 1.5F})));
  CHECK_FALSE(overlapsBothWays(a, unitBoxAt({-1.5F, 0.5F, 0.5F})));
  // A tiny gap still separates.
  CHECK_FALSE(overlapsBothWays(a, unitBoxAt({1.001F, 0.0F, 0.0F})));
}

TEST_CASE("touching boxes count as overlapping") {
  const Aabb a = unitBoxAt({0.0F, 0.0F, 0.0F});
  SUBCASE("face to face") {
    CHECK(overlapsBothWays(a, unitBoxAt({1.0F, 0.0F, 0.0F})));
  }
  SUBCASE("resting on top, like a box on the floor") {
    const Aabb floor{{-5.0F, -1.0F, -5.0F}, {5.0F, 0.0F, 5.0F}};
    CHECK(overlapsBothWays(a, floor));
  }
  SUBCASE("edge to edge") {
    CHECK(overlapsBothWays(a, unitBoxAt({1.0F, 1.0F, 0.0F})));
  }
  SUBCASE("corner to corner") {
    CHECK(overlapsBothWays(a, unitBoxAt({1.0F, 1.0F, 1.0F})));
  }
}

TEST_CASE("merge encloses both boxes and nothing more") {
  const Aabb a{{0.0F, 0.0F, 0.0F}, {1.0F, 2.0F, 1.0F}};
  const Aabb b{{3.0F, -1.0F, 0.5F}, {4.0F, 1.0F, 0.75F}};
  const Aabb both = merge(a, b);
  CHECK(both.min == glm::vec3(0.0F, -1.0F, 0.0F));
  CHECK(both.max == glm::vec3(4.0F, 2.0F, 1.0F));
  CHECK(merge(b, a).min == both.min);
  CHECK(merge(b, a).max == both.max);

  // Merging with itself, or with a box inside it, changes nothing.
  CHECK(merge(a, a).min == a.min);
  CHECK(merge(a, a).max == a.max);
  const Aabb inside{{0.2F, 0.2F, 0.2F}, {0.8F, 0.8F, 0.8F}};
  CHECK(merge(a, inside).min == a.min);
  CHECK(merge(a, inside).max == a.max);
}

TEST_CASE(
    "an unrotated box's AABB is its position plus and minus half its size") {
  Transform transform;
  transform.position = {1.0F, 0.5F, -2.0F};
  transform.scale = {2.0F, 1.0F, 0.5F};
  const Aabb box = aabbFromTransform(transform);
  checkClose(box.min, {0.0F, 0.0F, -2.25F});
  checkClose(box.max, {2.0F, 1.0F, -1.75F});
}

TEST_CASE("a quarter turn about y swaps the box's x and z extents") {
  Transform transform;
  transform.scale = {4.0F, 1.0F, 0.5F}; // a plank along x
  transform.rotation =
      rubblesim::rotationFromEulerRadians({0.0F, glm::half_pi<float>(), 0.0F});
  const Aabb box = aabbFromTransform(transform);
  // cos(90°) is not exactly 0 in floats, so allow a tiny error.
  CHECK(box.max.x == doctest::Approx(0.25F).epsilon(1e-5));
  CHECK(box.max.z == doctest::Approx(2.0F).epsilon(1e-5));
  CHECK(box.max.y == doctest::Approx(0.5F).epsilon(1e-5));
}

TEST_CASE("a box turned 45 degrees gets a larger enclosing AABB") {
  Transform transform;
  transform.rotation = rubblesim::rotationFromEulerRadians(
      {0.0F, glm::quarter_pi<float>(), 0.0F});
  const Aabb box = aabbFromTransform(transform);
  // The unit square's corners now point along x and z, at half the diagonal.
  const float halfDiagonal = 0.5F * glm::root_two<float>();
  checkClose(box.max, {halfDiagonal, 0.5F, halfDiagonal});
  checkClose(box.min, -box.max);
}

TEST_CASE("the AABB matches the extremes of the transformed corners") {
  // The reference: transform all 8 corners of the unit cube and take the
  // lowest and highest of each coordinate. aabbFromTransform skips the corners
  // but must give the same answer, for any position, rotation and size.
  rubblesim::Random random(2026);
  for (int trial = 0; trial < 200; ++trial) {
    Transform transform;
    transform.position = {random.uniform(-5.0F, 5.0F),
                          random.uniform(-5.0F, 5.0F),
                          random.uniform(-5.0F, 5.0F)};
    transform.rotation = rubblesim::rotationFromEulerRadians(
        {random.uniform(-3.2F, 3.2F), random.uniform(-3.2F, 3.2F),
         random.uniform(-3.2F, 3.2F)});
    transform.scale = {random.uniform(0.05F, 4.0F), random.uniform(0.05F, 4.0F),
                       random.uniform(0.05F, 4.0F)};

    const glm::mat4 model = rubblesim::modelMatrix(transform);
    glm::vec3 lowest(1e9F);
    glm::vec3 highest(-1e9F);
    for (int corner = 0; corner < 8; ++corner) {
      const glm::vec4 local{(corner & 1) != 0 ? 0.5F : -0.5F,
                            (corner & 2) != 0 ? 0.5F : -0.5F,
                            (corner & 4) != 0 ? 0.5F : -0.5F, 1.0F};
      const glm::vec3 world(model * local);
      lowest = glm::min(lowest, world);
      highest = glm::max(highest, world);
    }

    const Aabb box = aabbFromTransform(transform);
    CAPTURE(trial);
    checkClose(box.min, lowest);
    checkClose(box.max, highest);
  }
}
