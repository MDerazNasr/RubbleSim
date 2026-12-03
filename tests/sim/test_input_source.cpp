#include "rubblesim/sim/InputSource.h"
#include "rubblesim/sim/World.h"

#include <doctest/doctest.h>

#include <memory>

using rubblesim::InputCommand;
using rubblesim::InputSource;
using rubblesim::moveFromKeys;
using rubblesim::ScriptedInput;
using rubblesim::World;

namespace {

InputCommand move(float x, float z) {
  InputCommand command;
  command.pusherMove = {x, z};
  return command;
}

} // namespace

TEST_CASE("Keys map to directions on the floor") {
  CHECK(moveFromKeys(false, false, false, true) == glm::vec2{1.0F, 0.0F});
  CHECK(moveFromKeys(true, false, false, false) == glm::vec2{0.0F, -1.0F});
  CHECK(moveFromKeys(false, false, false, false) == glm::vec2{0.0F, 0.0F});
}

TEST_CASE("Opposite keys cancel") {
  CHECK(moveFromKeys(true, true, true, true) == glm::vec2{0.0F, 0.0F});
}

TEST_CASE("Diagonals are no faster than straight lines") {
  const glm::vec2 diagonal = moveFromKeys(true, false, false, true);

  CHECK(diagonal.x == doctest::Approx(0.7071F));
  CHECK(diagonal.y == doctest::Approx(-0.7071F));
}

TEST_CASE("A script holds each command until the next key") {
  ScriptedInput script({{10, move(1.0F, 0.0F)}, {20, move(0.0F, 1.0F)}});

  CHECK(script.commandFor(0) == InputCommand{});
  CHECK(script.commandFor(9) == InputCommand{});
  CHECK(script.commandFor(10) == move(1.0F, 0.0F));
  CHECK(script.commandFor(19) == move(1.0F, 0.0F));
  CHECK(script.commandFor(20) == move(0.0F, 1.0F));
  CHECK(script.commandFor(1000) == move(0.0F, 1.0F));
}

TEST_CASE("Script keys given out of order are sorted") {
  ScriptedInput script({{30, move(0.0F, -1.0F)},
                        {10, move(1.0F, 0.0F)},
                        {20, move(0.0F, 1.0F)}});

  CHECK(script.commandFor(5) == InputCommand{});
  CHECK(script.commandFor(15) == move(1.0F, 0.0F));
  CHECK(script.commandFor(25) == move(0.0F, 1.0F));
  CHECK(script.commandFor(35) == move(0.0F, -1.0F));
}

TEST_CASE("The world receives the source's command for each tick") {
  World world;
  std::unique_ptr<InputSource> source = std::make_unique<ScriptedInput>(
      std::vector<rubblesim::ScriptKey>{{3, move(-1.0F, 0.0F)}});
  for (int i = 0; i < 5; ++i) {
    world.step(source->commandFor(world.tick()));
    const InputCommand expected =
        world.tick() - 1 >= 3 ? move(-1.0F, 0.0F) : InputCommand{};
    CHECK(world.state().lastCommand == expected);
  }
}
