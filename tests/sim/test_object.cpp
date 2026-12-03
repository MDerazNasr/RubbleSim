#include "rubblesim/sim/Object.h"

#include <doctest/doctest.h>

#include <cstring>
#include <new>
#include <type_traits>

using rubblesim::inverseMass;
using rubblesim::Object;

// Snapshots copy objects with memcpy and hashes read their bytes (Phase 5).
// That is only valid for trivially copyable types: no pointers to fix up, no
// custom copy code.
static_assert(std::is_trivially_copyable_v<Object>,
              "Object must stay plain data so snapshots can copy its bytes");

TEST_CASE("A new object is a dynamic, awake 1 kg box at rest") {
  const Object object;

  CHECK(object.shape == rubblesim::Shape::Box);
  CHECK(object.velocity == glm::vec3(0.0F, 0.0F, 0.0F));
  CHECK(object.mass == 1.0F);
  CHECK_FALSE(object.isStatic);
  CHECK_FALSE(object.isKinematic);
  CHECK_FALSE(object.isSleeping);
}

TEST_CASE("Inverse mass is 1 / mass for dynamic objects") {
  Object object;
  object.mass = 4.0F;

  CHECK(inverseMass(object) == 0.25F);
}

TEST_CASE("Static objects and objects without mass can't be moved") {
  Object wall;
  wall.mass = 1000.0F;
  wall.isStatic = true;
  Object massless;
  massless.mass = 0.0F;

  CHECK(inverseMass(wall) == 0.0F);
  CHECK(inverseMass(massless) == 0.0F);
}

TEST_CASE("Copying an object's bytes gives an identical object") {
  Object original;
  original.id = 7;
  original.transform.position = {1.0F, 2.0F, 3.0F};
  original.velocity = {0.5F, 0.0F, -0.5F};
  original.isSleeping = true;

  Object copy;
  std::memcpy(&copy, &original, sizeof(Object));

  CHECK(copy.id == 7);
  CHECK(copy.transform.position == original.transform.position);
  CHECK(copy.velocity == original.velocity);
  CHECK(copy.isSleeping);
}

// Every byte of an Object must be set by its constructor. Build one on memory
// full of 0x00 and one on memory full of 0xFF: if any byte is padding the
// constructor doesn't set, the two differ there.
TEST_CASE("An object has no unset padding bytes") {
  alignas(Object) unsigned char zeros[sizeof(Object)];
  alignas(Object) unsigned char ones[sizeof(Object)];
  std::memset(zeros, 0x00, sizeof(Object));
  std::memset(ones, 0xFF, sizeof(Object));
  new (zeros) Object; // default-initialized: only the members are set
  new (ones) Object;

  CHECK(std::memcmp(zeros, ones, sizeof(Object)) == 0);
}
