#pragma once

#include <cstdint>

namespace rubblesim {

// A small, fast random number generator (SplitMix64) whose results depend only
// on the seed: the same seed gives the same numbers on every run, compiler and
// machine.
//
// We don't use std::uniform_real_distribution: the standard fixes what
// std::mt19937 produces, but not how distributions turn that into numbers, so
// two standard libraries can give different layouts for the same seed.
class Random {
public:
  explicit Random(std::uint64_t seed) : state(seed) {}

  // The next 64 random bits.
  std::uint64_t next();

  // A number in [min, max), from 24 random bits: every float in the range
  // comes out the same everywhere.
  float uniform(float min, float max);

  // A whole number from 0 to count - 1. count must be at least 1.
  int below(int count);

private:
  std::uint64_t state;
};

} // namespace rubblesim
