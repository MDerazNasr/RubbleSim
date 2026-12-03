#include "rubblesim/sim/Random.h"

namespace rubblesim {

std::uint64_t Random::next() {
  // SplitMix64 (Steele, Lea and Flood, 2014): step a counter by a large odd
  // constant, then scramble its bits so neighbouring counts look unrelated.
  state += 0x9E3779B97F4A7C15ULL;
  std::uint64_t z = state;
  z = (z ^ (z >> 30U)) * 0xBF58476D1CE4E5B9ULL;
  z = (z ^ (z >> 27U)) * 0x94D049BB133111EBULL;
  return z ^ (z >> 31U);
}

float Random::uniform(float min, float max) {
  // The top 24 bits as a fraction in [0, 1): a float holds 24 bits exactly.
  constexpr float kScale = 1.0F / 16777216.0F; // 2^-24
  const float fraction = static_cast<float>(next() >> 40U) * kScale;
  return min + (max - min) * fraction;
}

int Random::below(int count) {
  // The remainder is very slightly uneven for counts that don't divide 2^64,
  // far too little to matter for placing rubble.
  return static_cast<int>(next() % static_cast<std::uint64_t>(count));
}

} // namespace rubblesim
