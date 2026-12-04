#include "rubblesim/sim/Scenario.h"
#include "rubblesim/sim/SceneBuilder.h"
#include "rubblesim/sim/World.h"

#include <doctest/doctest.h>

#include <cstring>

using rubblesim::InputCommand;
using rubblesim::Object;
using rubblesim::World;

namespace {

// A world with the pusher blade at (x, z), facing -z, driving at 2 m/s.
struct Arena {
  World world;
  std::uint32_t pusherId = 0;
};

Arena arenaWithPusher(float x, float z) {
  Arena arena;
  Object blade;
  blade.transform.position = {x, 0.25F, z};
  blade.transform.scale = {1.4F, 0.5F, 0.15F};
  arena.pusherId = arena.world.addObject(blade);
  arena.world.setPusher(arena.pusherId, 2.0F);
  return arena;
}

std::uint32_t addWall(World &world, const glm::vec3 &position,
                      const glm::vec3 &size) {
  Object wall;
  wall.transform.position = position;
  wall.transform.scale = size;
  wall.isStatic = true;
  return world.addObject(wall);
}

std::uint32_t addCrate(World &world, float x, float z, float mass = 20.0F) {
  Object crate;
  crate.transform.position = {x, 0.3F, z};
  crate.transform.scale = {0.6F, 0.6F, 0.6F};
  crate.mass = mass;
  return world.addObject(crate);
}

InputCommand drive(float x, float z) {
  InputCommand command;
  command.pusherMove = {x, z};
  return command;
}

void run(World &world, int ticks, const InputCommand &command) {
  for (int i = 0; i < ticks; ++i) {
    world.step(command);
  }
}

// A wall across the arena whose near face is at z = 0.
std::uint32_t wallAcross(World &world) {
  return addWall(world, {0.0F, 0.5F, -0.1F}, {10.0F, 1.0F, 0.2F});
}

} // namespace

TEST_CASE("The pusher stops at a wall instead of driving through it") {
  Arena arena = arenaWithPusher(0.0F, 2.0F);
  const std::uint32_t wall = wallAcross(arena.world);
  run(arena.world, 240, drive(0.0F, -1.0F)); // 2 s: would reach z = -2

  const Object &blade = arena.world.objects()[arena.pusherId];
  CHECK(blade.bounds.min.z >=
        arena.world.objects()[wall].bounds.max.z - 0.0001F);
  CHECK(blade.bounds.min.z < 0.02F); // it did get there
  CHECK(blade.velocity.z == doctest::Approx(0.0F));
}

TEST_CASE("Driving diagonally into a wall, the pusher slides along it") {
  Arena arena = arenaWithPusher(0.0F, 1.0F);
  wallAcross(arena.world);
  // Up against the wall first, then diagonally (no turning: same heading).
  run(arena.world, 120, drive(0.0F, -1.0F));
  const float startX =
      arena.world.objects()[arena.pusherId].transform.position.x;
  InputCommand diagonal = drive(0.6F, -0.8F);
  arena.world.step(diagonal);
  const Object &blade = arena.world.objects()[arena.pusherId];
  // Sideways speed kept (0.6 x 2 m/s), speed into the wall removed.
  CHECK(blade.velocity.x == doctest::Approx(1.2F));
  CHECK(blade.velocity.z == doctest::Approx(0.0F));
  CHECK(blade.transform.position.x > startX);
}

TEST_CASE("A crate pinned against a wall stops the pusher") {
  Arena arena = arenaWithPusher(0.0F, 2.0F);
  const std::uint32_t wall = wallAcross(arena.world);
  const std::uint32_t crate = addCrate(arena.world, 0.0F, 1.0F);
  run(arena.world, 360, drive(0.0F, -1.0F)); // 3 s of trying

  const Object &box = arena.world.objects()[crate];
  const Object &blade = arena.world.objects()[arena.pusherId];
  // The crate stays out of the wall (within the slop) and the pusher stays
  // behind the crate: nothing is squeezed through anything.
  CHECK(box.bounds.min.z >= arena.world.objects()[wall].bounds.max.z - 0.006F);
  CHECK(blade.bounds.min.z >= box.bounds.max.z - 0.006F);
  CHECK(blade.velocity.z == doctest::Approx(0.0F));
}

TEST_CASE("A row of crates against a wall stops the pusher too") {
  Arena arena = arenaWithPusher(0.0F, 3.0F);
  const std::uint32_t wall = wallAcross(arena.world);
  const std::uint32_t near = addCrate(arena.world, 0.0F, 2.0F);
  const std::uint32_t far = addCrate(arena.world, 0.1F, 1.0F);
  run(arena.world, 480, drive(0.0F, -1.0F));

  const auto &objects = arena.world.objects();
  CHECK(objects[far].bounds.min.z >= objects[wall].bounds.max.z - 0.006F);
  CHECK(objects[near].bounds.min.z >= objects[far].bounds.max.z - 0.006F);
  CHECK(objects[arena.pusherId].bounds.min.z >=
        objects[near].bounds.max.z - 0.006F);
}

TEST_CASE("Nothing slows the pusher: it shoves a 500 kg crate at full speed") {
  Arena arena = arenaWithPusher(0.0F, 2.0F);
  const std::uint32_t crate = addCrate(arena.world, 0.0F, 1.0F, 500.0F);
  run(arena.world, 120, drive(0.0F, -1.0F));

  CHECK(arena.world.objects()[arena.pusherId].velocity.z ==
        doctest::Approx(-2.0F));
  CHECK(arena.world.objects()[crate].velocity.z ==
        doctest::Approx(-2.0F).epsilon(0.01));
}

TEST_CASE("A crate thrown at the pusher bounces off; the pusher doesn't move") {
  Arena arena = arenaWithPusher(0.0F, 0.0F);
  Object thrown;
  thrown.transform.position = {0.0F, 0.3F, -1.0F};
  thrown.transform.scale = {0.6F, 0.6F, 0.6F};
  thrown.velocity = {0.0F, 0.0F, 4.0F};
  thrown.mass = 200.0F;
  thrown.restitution = 0.5F;
  const std::uint32_t crate = arena.world.addObject(thrown);
  run(arena.world, 60, InputCommand{});

  const Object &blade = arena.world.objects()[arena.pusherId];
  CHECK(blade.transform.position == glm::vec3(0.0F, 0.25F, 0.0F));
  CHECK(arena.world.objects()[crate].velocity.z < 0.0F); // bounced back
}

TEST_CASE("In the doorway the pusher can't drive through the dividing wall") {
  World world =
      rubblesim::buildScene(
          rubblesim::loadScenario(RUBBLESIM_CONFIG_DIR "/blocked_doorway.json"))
          .world;
  const std::uint32_t pusherId = world.pusher()->objectId;
  // Shift right of the doorway, then drive at the wall for 4 s.
  run(world, 75, drive(1.0F, 0.0F));
  run(world, 480, drive(0.0F, -1.0F));

  // The dividing wall's near face is at z = 0.1.
  CHECK(world.objects()[pusherId].bounds.min.z >= 0.1F - 0.0001F);
}

TEST_CASE("Blocked pushing stays deterministic") {
  World runs[2] = {arenaWithPusher(0.0F, 3.0F).world,
                   arenaWithPusher(0.0F, 3.0F).world};
  for (World &world : runs) {
    wallAcross(world);
    addCrate(world, 0.0F, 2.0F);
    addCrate(world, 0.3F, 1.0F, 5.0F);
    run(world, 300, drive(0.3F, -1.0F));
  }
  CHECK(std::memcmp(runs[0].objects().data(), runs[1].objects().data(),
                    runs[0].objects().size() * sizeof(Object)) == 0);
}
