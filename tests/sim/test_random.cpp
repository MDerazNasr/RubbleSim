#include "rubblesim/sim/Random.h"

#include <doctest/doctest.h>

using rubblesim::Random;

TEST_CASE("SplitMix64 matches its published reference values") {
  Random random(0);

  CHECK(random.next() == 0xE220A8397B1DCDAFULL);
  CHECK(random.next() == 0x6E789E6AA1B965F4ULL);
  CHECK(random.next() == 0x06C45D188009454FULL);
}

TEST_CASE("The same seed gives the same numbers") {
  Random a(42);
  Random b(42);
  for (int i = 0; i < 1000; ++i) {
    REQUIRE(a.next() == b.next());
  }
}

TEST_CASE("Different seeds give different numbers") {
  Random a(1);
  Random b(2);

  CHECK(a.next() != b.next());
}

TEST_CASE("Uniform numbers stay in range and spread across it") {
  Random random(7);
  float lowest = 10.0F;
  float highest = -10.0F;
  double sum = 0.0;
  for (int i = 0; i < 10000; ++i) {
    const float value = random.uniform(-2.0F, 3.0F);
    REQUIRE(value >= -2.0F);
    REQUIRE(value < 3.0F);
    lowest = value < lowest ? value : lowest;
    highest = value > highest ? value : highest;
    sum += value;
  }
  CHECK(lowest < -1.9F);
  CHECK(highest > 2.9F);
  CHECK(sum / 10000.0 == doctest::Approx(0.5).epsilon(0.05));
}

TEST_CASE("below(n) gives every value from 0 to n - 1") {
  Random random(3);
  int counts[4] = {0, 0, 0, 0};
  for (int i = 0; i < 4000; ++i) {
    const int value = random.below(4);
    REQUIRE(value >= 0);
    REQUIRE(value < 4);
    ++counts[value];
  }
  for (const int count : counts) {
    CHECK(count > 850);
  }
}
