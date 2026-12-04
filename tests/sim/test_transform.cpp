#include "rubblesim/sim/Transform.h"

#include <doctest/doctest.h>
#include <glm/ext/quaternion_geometric.hpp>
#include <glm/geometric.hpp>
#include <glm/gtc/constants.hpp>
#include <glm/gtc/matrix_transform.hpp>
#include <glm/vec4.hpp>

using rubblesim::modelMatrix;
using rubblesim::Transform;

namespace {

constexpr float kQuarterTurn = glm::half_pi<float>(); // 90 degrees in radians

// Compares with a tolerance: computed values such as cos(90 degrees) come out
// as about -0.00000004, not exactly 0.
void checkNear(const glm::vec4 &actual, const glm::vec4 &expected) {
  for (int i = 0; i < 4; ++i) {
    CAPTURE(i);
    CHECK(actual[i] == doctest::Approx(expected[i]));
  }
}

} // namespace

// A default Transform must leave an object where its mesh was modelled: at the
// origin, unrotated, at its original size.
TEST_CASE("Transform defaults to identity") {
  const rubblesim::Transform transform;

  CHECK(transform.position == glm::vec3(0.0F, 0.0F, 0.0F));
  CHECK(transform.rotation == glm::quat(1.0F, 0.0F, 0.0F, 0.0F)); // not turned
  CHECK(transform.scale == glm::vec3(1.0F, 1.0F, 1.0F));
}

TEST_CASE("Model matrix of a default Transform changes nothing") {
  const Transform transform;

  checkNear(modelMatrix(transform) * glm::vec4(1.0F, 2.0F, 3.0F, 1.0F),
            glm::vec4(1.0F, 2.0F, 3.0F, 1.0F));
}

TEST_CASE("Model matrix translates points") {
  Transform transform;
  transform.position = {1.0F, 2.0F, 3.0F};

  checkNear(modelMatrix(transform) * glm::vec4(0.0F, 0.0F, 0.0F, 1.0F),
            glm::vec4(1.0F, 2.0F, 3.0F, 1.0F));
}

// w = 0 marks a direction, which has no position to move.
TEST_CASE("Model matrix does not translate directions") {
  Transform transform;
  transform.position = {1.0F, 2.0F, 3.0F};

  checkNear(modelMatrix(transform) * glm::vec4(1.0F, 0.0F, 0.0F, 0.0F),
            glm::vec4(1.0F, 0.0F, 0.0F, 0.0F));
}

TEST_CASE("Model matrix scales each axis") {
  Transform transform;
  transform.scale = {2.0F, 3.0F, 4.0F};

  checkNear(modelMatrix(transform) * glm::vec4(1.0F, 1.0F, 1.0F, 1.0F),
            glm::vec4(2.0F, 3.0F, 4.0F, 1.0F));
}

TEST_CASE("Model matrix rotates counter-clockwise about Y") {
  Transform transform;
  transform.rotation =
      rubblesim::rotationFromEulerRadians({0.0F, kQuarterTurn, 0.0F});

  checkNear(modelMatrix(transform) * glm::vec4(1.0F, 0.0F, 0.0F, 1.0F),
            glm::vec4(0.0F, 0.0F, -1.0F, 1.0F));
}

// X turns +Y into +Z, then Y turns +Z into +X. Y first would give +Z.
TEST_CASE("Model matrix rotates about X before Y") {
  Transform transform;
  transform.rotation =
      rubblesim::rotationFromEulerRadians({kQuarterTurn, kQuarterTurn, 0.0F});

  checkNear(modelMatrix(transform) * glm::vec4(0.0F, 1.0F, 0.0F, 1.0F),
            glm::vec4(1.0F, 0.0F, 0.0F, 1.0F));
}

// Y turns +Z into +X, then Z turns +X into +Y. Z first would give +X.
TEST_CASE("Model matrix rotates about Y before Z") {
  Transform transform;
  transform.rotation =
      rubblesim::rotationFromEulerRadians({0.0F, kQuarterTurn, kQuarterTurn});

  checkNear(modelMatrix(transform) * glm::vec4(0.0F, 0.0F, 1.0F, 1.0F),
            glm::vec4(0.0F, 1.0F, 0.0F, 1.0F));
}

// (1,0,0) scales to (2,0,0), turns to (0,0,-2), moves to (1,2,1).
TEST_CASE("Model matrix scales, then rotates, then translates") {
  Transform transform;
  transform.position = {1.0F, 2.0F, 3.0F};
  transform.rotation =
      rubblesim::rotationFromEulerRadians({0.0F, kQuarterTurn, 0.0F});
  transform.scale = {2.0F, 1.0F, 1.0F};

  checkNear(modelMatrix(transform) * glm::vec4(1.0F, 0.0F, 0.0F, 1.0F),
            glm::vec4(1.0F, 2.0F, 1.0F, 1.0F));
}

// The slope x + y = const has normal (1,1,0) and runs along (1,-1,0). After
// stretching X the normal must still be perpendicular to the slope.
TEST_CASE("Normal matrix keeps normals perpendicular under uneven scale") {
  Transform transform;
  transform.rotation = rubblesim::rotationFromEulerRadians({0.3F, 0.5F, 0.7F});
  transform.scale = {4.0F, 1.0F, 1.0F};
  const glm::mat4 model = modelMatrix(transform);
  const glm::vec3 normal{1.0F, 1.0F, 0.0F};
  const glm::vec3 slope = glm::mat3(model) * glm::vec3(1.0F, -1.0F, 0.0F);

  CHECK(glm::dot(rubblesim::normalMatrix(model) * normal, slope) ==
        doctest::Approx(0.0F));
  // Using the model matrix directly gets it wrong, so this test means
  // something.
  CHECK(glm::dot(glm::mat3(model) * normal, slope) == doctest::Approx(15.0F));
}

TEST_CASE("Normal matrix is the rotation when nothing is scaled or moved") {
  Transform transform;
  transform.position = {5.0F, 6.0F, 7.0F};
  transform.rotation =
      rubblesim::rotationFromEulerRadians({0.0F, kQuarterTurn, 0.0F});

  checkNear(glm::vec4(rubblesim::normalMatrix(modelMatrix(transform)) *
                          glm::vec3(1.0F, 0.0F, 0.0F),
                      0.0F),
            glm::vec4(0.0F, 0.0F, -1.0F, 0.0F));
}

// The rotation used to be stored as three angles and turned into a matrix with
// three glm::rotate calls, X first. The quaternion built from the same angles
// must give the same matrix, so scenario files mean what they always meant.
TEST_CASE("Rotations from angles match the old angle-by-angle matrix") {
  const glm::vec3 xAxis{1.0F, 0.0F, 0.0F};
  const glm::vec3 yAxis{0.0F, 1.0F, 0.0F};
  const glm::vec3 zAxis{0.0F, 0.0F, 1.0F};
  for (const glm::vec3 &angles :
       {glm::vec3(0.3F, 0.5F, 0.7F), glm::vec3(-2.9F, 1.1F, 0.0F),
        glm::vec3(kQuarterTurn, kQuarterTurn, 0.0F),
        glm::vec3(3.1F, -3.1F, 1.7F)}) {
    glm::mat4 old{1.0F};
    old = glm::rotate(old, angles.z, zAxis);
    old = glm::rotate(old, angles.y, yAxis);
    old = glm::rotate(old, angles.x, xAxis);
    Transform transform;
    transform.rotation = rubblesim::rotationFromEulerRadians(angles);
    const glm::mat4 now = modelMatrix(transform);
    for (int column = 0; column < 4; ++column) {
      for (int row = 0; row < 4; ++row) {
        CAPTURE(column);
        CAPTURE(row);
        CHECK(now[column][row] ==
              doctest::Approx(old[column][row]).epsilon(1e-5));
      }
    }
  }
}

TEST_CASE("Rotations are unit quaternions, and no angles means not turned") {
  CHECK(rubblesim::rotationFromEulerRadians({0.0F, 0.0F, 0.0F}) ==
        glm::quat(1.0F, 0.0F, 0.0F, 0.0F));
  const glm::quat turned =
      rubblesim::rotationFromEulerRadians({0.3F, 0.5F, 0.7F});
  CHECK(glm::length(turned) == doctest::Approx(1.0F));
  // A quarter turn about y is (cos 45°, 0, sin 45°, 0).
  const glm::quat quarter =
      rubblesim::rotationFromEulerRadians({0.0F, kQuarterTurn, 0.0F});
  CHECK(quarter.w == doctest::Approx(0.70710678F));
  CHECK(quarter.y == doctest::Approx(0.70710678F));
  CHECK(quarter.x == 0.0F);
  CHECK(quarter.z == 0.0F);
}
