#pragma once

namespace rubblesim {

// Pause and single step. Both act on simulation ticks: the frame loop asks how
// many of the clock's steps to actually run.
class PauseControl {
public:
  void togglePause() { paused = !paused; }
  bool isPaused() const { return paused; }

  // While paused, runs exactly one more tick at the next frame. Ignored while
  // running.
  void requestSingleStep() {
    if (paused) {
      ++pendingSteps;
    }
  }

  // Given the steps the clock says are due this frame, returns how many to run.
  // While paused the due steps are thrown away, so unpausing doesn't jump ahead
  // by the time spent paused.
  int stepsToRun(int dueSteps);

private:
  bool paused = false;
  int pendingSteps = 0;
};

} // namespace rubblesim
