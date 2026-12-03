#pragma once

namespace rubblesim {

// Turns real frame times into a whole number of fixed simulation steps.
//
// Frames take however long they take (16.7 ms at 60 Hz, more when the machine
// is busy); the simulation always steps by the same timestep. Each frame's time
// is added to an accumulator, and every full timestep in it becomes one step.
// The remainder carries over to the next frame, so no time is lost or invented.
class FixedStepClock {
public:
  // maxStepsPerFrame limits catching up after a slow frame; time beyond it is
  // dropped, so the simulation runs slower for a moment instead of falling
  // further and further behind.
  explicit FixedStepClock(double timestepSeconds, int maxStepsPerFrame = 8);

  // Adds one frame's duration and returns how many steps to run now.
  int advance(double frameSeconds);

  // Time accumulated but not yet stepped, as a fraction of a timestep (0 to 1).
  double leftoverFraction() const { return accumulator / timestep; }

private:
  double timestep;
  int maxSteps;
  double accumulator = 0.0;
};

} // namespace rubblesim
