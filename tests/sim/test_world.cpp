#include "rubblesim/sim/World.h"

#include <doctest/doctest.h>

#include <cstring>

using rubblesim::InputCommand;
using rubblesim::Object;
using rubblesim::World;

namespace {

Object movingBox(const glm::vec3 &velocity) {
  Object object;
  object.velocity = velocity;
  // It rests on the floor; frictionless, so these tests see pure motion.
  object.friction = 0.0F;
  return object;
}

// Steps the world with an empty command.
void run(World &world, int ticks) {
  for (int i = 0; i < ticks; ++i) {
    world.step(InputCommand{});
  }
}

// True if both worlds hold exactly the same bytes for every object.
bool sameObjects(const World &a, const World &b) {
  return a.objects().size() == b.objects().size() &&
         std::memcmp(a.objects().data(), b.objects().data(),
                     a.objects().size() * sizeof(Object)) == 0;
}

} // namespace

TEST_CASE("A new world is empty, at tick 0, stepping 120 times a second") {
  const World world;

  CHECK(world.objects().empty());
  CHECK(world.tick() == 0);
  CHECK(world.timestepSeconds() == doctest::Approx(1.0 / 120.0));
}

TEST_CASE("Objects get ids in creation order, equal to their index") {
  World world;
  Object object;
  object.id = 99; // ignored

  CHECK(world.addObject(object) == 0);
  CHECK(world.addObject(object) == 1);
  CHECK(world.objects()[1].id == 1);
}

TEST_CASE("Each step advances the tick by exactly one") {
  World world;
  run(world, 5);

  CHECK(world.tick() == 5);
}

TEST_CASE("One second of steps moves an object by its velocity") {
  World world;
  world.addObject(movingBox({1.0F, 0.0F, -2.0F}));
  run(world, 120);

  const glm::vec3 position = world.objects()[0].transform.position;
  CHECK(position.x == doctest::Approx(1.0F));
  CHECK(position.z == doctest::Approx(-2.0F));
}

TEST_CASE("Static and sleeping objects don't move") {
  World world;
  Object wall = movingBox({1.0F, 0.0F, 0.0F});
  wall.isStatic = true;
  Object sleeper = movingBox({1.0F, 0.0F, 0.0F});
  sleeper.isSleeping = true;
  world.addObject(wall);
  world.addObject(sleeper);
  run(world, 10);

  CHECK(world.objects()[0].transform.position.x == 0.0F);
  CHECK(world.objects()[1].transform.position.x == 0.0F);
}

TEST_CASE("The world remembers the last command") {
  World world;
  InputCommand command;
  command.pusherMove = {1.0F, -1.0F};
  world.step(command);

  CHECK(world.state().lastCommand.pusherMove == command.pusherMove);
}

// The foundation of replay: the same start and commands give the same bytes.
TEST_CASE("Two worlds with the same setup stay bit-for-bit identical") {
  World first;
  World second;
  for (World *world : {&first, &second}) {
    world->addObject(movingBox({0.3F, 0.0F, 0.7F}));
    world->addObject(movingBox({-1.1F, 0.0F, 0.01F}));
  }
  run(first, 1000);
  run(second, 1000);

  CHECK(sameObjects(first, second));
}

TEST_CASE("Restoring a snapshot rewinds the world exactly") {
  World world;
  world.addObject(movingBox({0.3F, 0.0F, 0.7F}));
  run(world, 50);
  const rubblesim::WorldState snapshot = world.state();
  World expected = world;
  run(expected, 50);

  run(world, 200);
  world.restore(snapshot);
  CHECK(world.tick() == 50);
  run(world, 50);
  CHECK(world.tick() == expected.tick());
  CHECK(sameObjects(world, expected));
}
