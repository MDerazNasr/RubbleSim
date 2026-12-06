#include "rubblesim/sim/World.h"

#include <doctest/doctest.h>

#include <type_traits>

using rubblesim::FrameSnapshot;
using rubblesim::Object;
using rubblesim::World;

// Read-only by type: code holding a snapshot can't change an object through it.
static_assert(
    std::is_const_v<
        std::remove_reference_t<decltype(*FrameSnapshot{}.objects.begin())>>,
    "A frame snapshot must only give read access to objects");

TEST_CASE("A frame shows the tick, simulated time and objects") {
  World world;
  Object box;
  box.velocity = {1.0F, 0.0F, 0.0F};
  box.friction = 0.0F; // slides on the floor without slowing
  world.addObject(box);
  for (int i = 0; i < 60; ++i) {
    world.step({});
  }

  const FrameSnapshot frame = world.frame();
  CHECK(frame.tick == 60);
  CHECK(frame.timeSeconds == doctest::Approx(0.5));
  REQUIRE(frame.objects.size() == 1);
  CHECK(frame.objects[0].transform.position.x == doctest::Approx(0.5F));
  CHECK_FALSE(frame.pusherId.has_value());
}

TEST_CASE("A frame is a view of the world's objects, not a copy") {
  World world;
  world.addObject(Object{});

  CHECK(world.frame().objects.data() == world.objects().data());
}

TEST_CASE("A frame names the pusher") {
  World world;
  world.addObject(Object{});
  world.addObject(Object{});
  world.setPusher(1, 2.0F);

  REQUIRE(world.frame().pusherId.has_value());
  CHECK(*world.frame().pusherId == 1);
}

TEST_CASE("A frame shows the contacts of the last step") {
  World world;
  Object bottom;
  bottom.transform.position = {0.0F, 0.25F, 0.0F};
  bottom.transform.scale = glm::vec3(0.5F);
  Object top = bottom;
  top.transform.position.y = 0.75F;
  world.addObject(bottom);
  world.addObject(top);
  CHECK(world.frame().contacts.empty()); // nothing stepped yet
  world.step({});
  const FrameSnapshot frame = world.frame();
  REQUIRE(frame.contacts.size() == 1);
  CHECK(frame.contacts[0].first == 0);
  CHECK(frame.contacts[0].second == 1);
  // The same contacts the world holds, not a copy.
  CHECK(frame.contacts.data() == world.state().contacts.contacts.data());
}

TEST_CASE("A frame shows the box engine's grid cells; MuJoCo has none") {
  Object crate;
  crate.transform.position = {0.5F, 0.5F, 0.5F};
  crate.transform.scale = glm::vec3(0.4F);
  World box;
  box.addObject(crate);
  CHECK(box.frame().gridCells.empty()); // nothing searched yet
  box.step({});
  const FrameSnapshot frame = box.frame();
  CHECK(frame.gridCellSize == 1.0F);
  REQUIRE(frame.gridCells.size() == 1);
  CHECK(frame.gridCells[0].coord == glm::ivec3(0, 0, 0));
  CHECK(frame.gridCells[0].objects == 1);

  rubblesim::PhysicsSettings settings;
  settings.engine = rubblesim::PhysicsEngine::Mujoco;
  World mujoco(1.0F / 120.0F, settings);
  mujoco.addObject(crate);
  mujoco.step({});
  CHECK(mujoco.frame().gridCells.empty());
  CHECK(mujoco.frame().gridCellSize == 0.0F);
}
