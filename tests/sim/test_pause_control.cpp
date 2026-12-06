#include "rubblesim/sim/FixedStepClock.h"
#include "rubblesim/sim/PauseControl.h"
#include "rubblesim/sim/World.h"

#include <doctest/doctest.h>

using rubblesim::FixedStepClock;
using rubblesim::PauseControl;
using rubblesim::World;

namespace {

// One frame of the app's loop: the clock decides what's due, pause decides what
// runs.
void frame(FixedStepClock &clock, PauseControl &pause, World &world) {
  const int steps = pause.stepsToRun(clock.advance(1.0 / 60.0));
  for (int i = 0; i < steps; ++i) {
    world.step({});
  }
}

} // namespace

TEST_CASE("Running passes the clock's steps straight through") {
  PauseControl pause;

  CHECK_FALSE(pause.isPaused());
  CHECK(pause.stepsToRun(2) == 2);
}

TEST_CASE("Paused runs no ticks, however long it lasts") {
  World world;
  FixedStepClock clock(world.timestepSeconds());
  PauseControl pause;
  pause.togglePause();
  for (int i = 0; i < 120; ++i) {
    frame(clock, pause, world);
  }

  CHECK(world.tick() == 0);
}

TEST_CASE("Each single step while paused runs exactly one tick") {
  World world;
  FixedStepClock clock(world.timestepSeconds());
  PauseControl pause;
  pause.togglePause();

  pause.requestSingleStep();
  frame(clock, pause, world);
  CHECK(world.tick() == 1);

  pause.requestSingleStep();
  pause.requestSingleStep();
  frame(clock, pause, world);
  frame(clock, pause, world);
  CHECK(world.tick() == 3);
}

TEST_CASE("Single step is ignored while running") {
  PauseControl pause;
  pause.requestSingleStep();
  pause.togglePause();

  CHECK(pause.stepsToRun(2) == 0);
}

TEST_CASE("Unpausing carries on at normal speed, without catching up") {
  World world;
  FixedStepClock clock(world.timestepSeconds());
  PauseControl pause;
  pause.togglePause();
  for (int i = 0; i < 60; ++i) { // one second paused
    frame(clock, pause, world);
  }
  pause.togglePause();
  frame(clock, pause, world);

  CHECK(world.tick() <= 3); // two steps a frame, not a second's backlog
}
