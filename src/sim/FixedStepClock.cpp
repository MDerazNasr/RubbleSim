#include "rubblesim/sim/FixedStepClock.h"

namespace rubblesim {

FixedStepClock::FixedStepClock(double timestepSeconds, int maxStepsPerFrame)
    : timestep(timestepSeconds), maxSteps(maxStepsPerFrame) {}

int FixedStepClock::advance(double frameSeconds) {
  if (frameSeconds > 0.0) { // a clock that seems to go backwards adds nothing
    accumulator += frameSeconds;
  }

  int steps = 0;
  while (accumulator >= timestep && steps < maxSteps) {
    accumulator -= timestep;
    ++steps;
  }

  // Still a full step behind after the limit: the machine can't keep up. Drop
  // the backlog, or each frame would have more to catch up than the last (the
  // "spiral of death").
  if (accumulator >= timestep) {
    accumulator = 0.0;
  }
  return steps;
}

} // namespace rubblesim
