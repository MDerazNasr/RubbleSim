// P4.3: the World steps through a PhysicsBackend. The box engine behaves as
// before, copies are independent, and scenarios choose the engine.
#include "rubblesim/physics/BoxBackend.h"
#include "rubblesim/physics/MujocoBackend.h"
#include "rubblesim/physics/PhysicsBackend.h"
#include "rubblesim/sim/Scenario.h"
#include "rubblesim/sim/SceneBuilder.h"
#include "rubblesim/sim/World.h"

#include <doctest/doctest.h>

#include <memory>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

using rubblesim::InputCommand;
using rubblesim::Object;
using rubblesim::PhysicsBackend;
using rubblesim::PhysicsEngine;
using rubblesim::PhysicsSettings;
using rubblesim::World;
using rubblesim::WorldState;

namespace {

// A stand-in engine that records what the World asks of it. Each step it moves
// every object 1 m along x, so tests can see it ran.
struct Calls {
  int steps = 0;
  int clones = 0;
  std::vector<std::uint64_t> ticksSeen;        // state.tick at each step
  std::vector<glm::vec3> pusherVelocitiesSeen; // pusher velocity at each step
};

class FakeBackend final : public PhysicsBackend {
public:
  explicit FakeBackend(std::shared_ptr<Calls> record)
      : calls(std::move(record)) {}

  PhysicsEngine engine() const override { return PhysicsEngine::Mujoco; }

  rubblesim::Aabb boundsOf(const Object &object) const override {
    return rubblesim::aabbFromTransform(object.transform);
  }

  void step(WorldState &state) override {
    ++calls->steps;
    calls->ticksSeen.push_back(state.tick);
    if (state.pusher) {
      calls->pusherVelocitiesSeen.push_back(
          state.objects[state.pusher->objectId].velocity);
    }
    for (Object &object : state.objects) {
      object.transform.position.x += 1.0F;
    }
  }

  std::unique_ptr<PhysicsBackend> clone() const override {
    ++calls->clones;
    return std::make_unique<FakeBackend>(*this);
  }

private:
  std::shared_ptr<Calls> calls; // shared with the test, and with clones
};

Object fallingBox(float x) {
  Object box;
  box.transform.position = {x, 3.0F, 0.0F};
  return box;
}

bool samePositions(const World &a, const World &b) {
  if (a.objects().size() != b.objects().size()) {
    return false;
  }
  for (std::size_t i = 0; i < a.objects().size(); ++i) {
    if (a.objects()[i].transform.position !=
        b.objects()[i].transform.position) {
      return false;
    }
  }
  return true;
}

std::string scenarioError(const std::string &json) {
  try {
    rubblesim::parseScenario(json, "test.json");
  } catch (const rubblesim::ScenarioError &error) {
    return error.what();
  }
  return "";
}

} // namespace

TEST_CASE("A world uses the box engine unless told otherwise") {
  const World world;
  CHECK(world.engine() == PhysicsEngine::Box);
  CHECK(rubblesim::engineName(world.engine()) == "box");
  CHECK(rubblesim::engineName(PhysicsEngine::Mujoco) == "mujoco");
}

TEST_CASE("The World calls its engine once per step, after driving the "
          "pusher") {
  auto calls = std::make_shared<Calls>();
  World world(1.0F / 120.0F, {}, std::make_unique<FakeBackend>(calls));
  CHECK(world.engine() == PhysicsEngine::Mujoco); // the fake says so
  world.addObject(fallingBox(0.0F));
  Object blade;
  const std::uint32_t bladeId = world.addObject(blade);
  world.setPusher(bladeId, 2.0F);

  InputCommand forward;
  forward.pusherMove = {0.0F, -1.0F};
  for (int i = 0; i < 3; ++i) {
    world.step(forward);
  }

  CHECK(calls->steps == 3);
  // The engine sees the tick before it is counted: counting is the World's.
  CHECK(calls->ticksSeen == std::vector<std::uint64_t>{0, 1, 2});
  CHECK(world.tick() == 3);
  // The pusher's velocity is already set from the command when the engine
  // runs.
  REQUIRE(calls->pusherVelocitiesSeen.size() == 3);
  CHECK(calls->pusherVelocitiesSeen[0] == glm::vec3(0.0F, 0.0F, -2.0F));
  CHECK(world.state().lastCommand.pusherMove == forward.pusherMove);
  // And whatever the engine does is what happens: here, 1 m a step.
  CHECK(world.objects()[0].transform.position.x == 3.0F);
}

TEST_CASE("A world can't be made without an engine") {
  CHECK_THROWS_AS(World(1.0F / 120.0F, {}, nullptr), std::invalid_argument);
}

TEST_CASE("Copying a world copies its engine; the copies are independent") {
  World original;
  original.addObject(fallingBox(0.0F));
  original.addObject(fallingBox(0.5F)); // overlaps the first: contacts
  for (int i = 0; i < 30; ++i) {
    original.step({});
  }

  World copy = original; // copy constructor
  CHECK(copy.engine() == PhysicsEngine::Box);
  CHECK(samePositions(copy, original));

  // The same steps give the same result in both...
  for (int i = 0; i < 60; ++i) {
    original.step({});
    copy.step({});
  }
  CHECK(samePositions(copy, original));
  CHECK(copy.tick() == original.tick());

  // ...and stepping one doesn't touch the other.
  const World before = copy;
  original.step({});
  CHECK(samePositions(copy, before));
  CHECK(copy.tick() + 1 == original.tick());

  // Copy assignment replaces everything, engine included.
  World assigned(1.0F / 60.0F);
  assigned = original;
  CHECK(assigned.timestepSeconds() == original.timestepSeconds());
  assigned.step({});
  original.step({});
  CHECK(samePositions(assigned, original));
}

TEST_CASE("Copying a world clones the engine instead of sharing it") {
  auto calls = std::make_shared<Calls>();
  World original(1.0F / 120.0F, {}, std::make_unique<FakeBackend>(calls));
  World copy = original;
  CHECK(calls->clones == 1);
  World assigned;
  assigned = original;
  CHECK(calls->clones == 2);
  CHECK(assigned.engine() == PhysicsEngine::Mujoco);

  // Moving hands the engine over: no clone.
  World moved = std::move(copy);
  CHECK(calls->clones == 2);
  moved.step({});
  CHECK(calls->steps == 1);
}

TEST_CASE("The engine factory makes either engine") {
  PhysicsSettings settings;
  settings.cellSize = 0.5F;
  const std::unique_ptr<PhysicsBackend> box =
      rubblesim::makePhysicsBackend(settings, 1.0F / 120.0F);
  REQUIRE(box != nullptr);
  CHECK(box->engine() == PhysicsEngine::Box);
  CHECK(dynamic_cast<rubblesim::BoxBackend *>(box.get()) != nullptr);

  settings.engine = PhysicsEngine::Mujoco;
  const std::unique_ptr<PhysicsBackend> mujoco =
      rubblesim::makePhysicsBackend(settings, 1.0F / 120.0F);
  REQUIRE(mujoco != nullptr);
  CHECK(mujoco->engine() == PhysicsEngine::Mujoco);
  CHECK(dynamic_cast<rubblesim::MujocoBackend *>(mujoco.get()) != nullptr);
  CHECK(World(1.0F / 120.0F, settings).engine() == PhysicsEngine::Mujoco);
}

TEST_CASE("Scenarios choose the engine with \"physics\"") {
  CHECK(rubblesim::parseScenario(R"({"name": "A"})", "test.json").engine ==
        PhysicsEngine::Box);
  const rubblesim::Scenario chosen =
      rubblesim::parseScenario(R"({"name": "A", "physics": "box"})", "t.json");
  CHECK(chosen.engine == PhysicsEngine::Box);
  CHECK(rubblesim::buildScene(chosen).world.engine() == PhysicsEngine::Box);

  const rubblesim::Scenario mujoco = rubblesim::parseScenario(
      R"({"name": "A", "physics": "mujoco"})", "t.json");
  CHECK(mujoco.engine == PhysicsEngine::Mujoco);
  CHECK(rubblesim::buildScene(mujoco).world.engine() == PhysicsEngine::Mujoco);
  CHECK(scenarioError(R"({"name": "A", "physics": "bullet"})") ==
        "test.json: /physics: expected \"box\" or \"mujoco\", got \"bullet\"");
  CHECK(scenarioError(R"({"name": "A", "physics": 3})").find("/physics") !=
        std::string::npos);
}
