#pragma once

#include <chrono>

namespace rubblesim {

// Measures one block of code (P5.10): it reads the clock when it is made and
// again when it is destroyed, at the closing brace of its block, and adds the
// time between, in seconds, to a running total:
//
//   double broadphase = 0.0;
//   {
//     ScopedTimer timer(broadphase);
//     pairs = grid.findPairs(objects);
//   } // timer destroyed here: broadphase += the time findPairs took
//
// The destructor runs however the block is left (the end, a return, an
// exception), so a timing can't be forgotten. This is RAII: tie an action to
// an object's lifetime.
//
// steady_clock: a clock that only ever moves forward at a steady rate, unlike
// the wall clock, which can jump when the computer sets its time. It measures
// wall time on this thread, including any time the operating system gave to
// other programs, not CPU cycles.
class ScopedTimer {
public:
  explicit ScopedTimer(double &totalSeconds)
      : total(totalSeconds), start(Clock::now()) {}

  ~ScopedTimer() {
    const std::chrono::duration<double> elapsed = Clock::now() - start;
    total += elapsed.count();
  }

  // A copy would add the same time twice.
  ScopedTimer(const ScopedTimer &) = delete;
  ScopedTimer &operator=(const ScopedTimer &) = delete;

private:
  using Clock = std::chrono::steady_clock;
  double &total;
  Clock::time_point start;
};

} // namespace rubblesim
