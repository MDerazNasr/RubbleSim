#include "rubblesim/sim/FixedStepClock.h"

#include <doctest/doctest.h>

using rubblesim::FixedStepClock;

namespace {
constexpr double kStep = 1.0 / 120.0;
} // namespace

TEST_CASE("A 60 Hz display gets two steps per frame") {
  FixedStepClock clock(kStep);
  int total = 0;
  for (int frame = 0; frame < 60; ++frame) {
    const int steps = clock.advance(1.0 / 60.0);
    CHECK(steps >= 1);
    CHECK(steps <= 3);
    total += steps;
  }
  // One second of frames is 120 steps, give or take rounding of the last one.
  CHECK(total >= 119);
  CHECK(total <= 120);
}

TEST_CASE("Short frames add up until a step is due") {
  FixedStepClock clock(kStep);

  CHECK(clock.advance(kStep * 0.4) == 0);
  CHECK(clock.advance(kStep * 0.4) == 0);
  CHECK(clock.advance(kStep * 0.4) == 1); // 1.2 steps' worth
  CHECK(clock.leftoverFraction() == doctest::Approx(0.2));
}

TEST_CASE("No time is lost over many uneven frames") {
  FixedStepClock clock(kStep);
  const double frames[] = {0.013, 0.021, 0.0167, 0.009, 0.030, 0.0167};
  double elapsed = 0.0;
  long long steps = 0;
  for (int repeat = 0; repeat < 100; ++repeat) {
    for (const double frame : frames) {
      elapsed += frame;
      steps += clock.advance(frame);
    }
  }
  // Every step taken plus what's left over accounts for all the time.
  CHECK((steps + clock.leftoverFraction()) * kStep ==
        doctest::Approx(elapsed).epsilon(1e-9));
}

TEST_CASE("A long pause catches up at most 8 steps and drops the rest") {
  FixedStepClock clock(kStep);

  CHECK(clock.advance(2.0) == 8); // 240 steps' worth
  CHECK(clock.leftoverFraction() == 0.0);
  CHECK(clock.advance(1.0 / 60.0) == 2); // back to normal straight away
}

TEST_CASE("Negative or zero frame times step nothing") {
  FixedStepClock clock(kStep);

  CHECK(clock.advance(-1.0) == 0);
  CHECK(clock.advance(0.0) == 0);
  CHECK(clock.leftoverFraction() == 0.0);
}
