#include "rubblesim/sim/PauseControl.h"

namespace rubblesim {

int PauseControl::stepsToRun(int dueSteps) {
  if (!paused) {
    return dueSteps;
  }
  const int steps = pendingSteps;
  pendingSteps = 0;
  return steps;
}

} // namespace rubblesim
