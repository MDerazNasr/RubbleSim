// P8.4: percentiles and the benchmark summary.
#include "rubblesim/profiling/BenchmarkSummary.h"

#include <doctest/doctest.h>

#include <cmath>
#include <limits>
#include <random>
#include <stdexcept>
#include <vector>

using rubblesim::percentile;

TEST_CASE("Percentile: refuses what has no answer") {
  CHECK_THROWS_AS(percentile({}, 50.0), std::invalid_argument);
  CHECK_THROWS_AS(percentile({1.0}, -0.1), std::invalid_argument);
  CHECK_THROWS_AS(percentile({1.0}, 100.1), std::invalid_argument);
  CHECK_THROWS_AS(percentile({1.0}, std::nan("")), std::invalid_argument);
}

TEST_CASE("Percentile: ends, middle and one value") {
  const std::vector<double> five{40.0, 15.0, 50.0, 20.0, 35.0}; // unsorted
  CHECK(percentile(five, 0.0) == 15.0);                         // the minimum
  CHECK(percentile(five, 100.0) == 50.0);                       // the maximum
  CHECK(percentile(five, 50.0) == 35.0); // odd count: the middle value
  CHECK(percentile({4.0, 1.0, 3.0, 2.0}, 50.0) == 2.5); // even: halfway
  CHECK(percentile({7.0}, 0.0) == 7.0);
  CHECK(percentile({7.0}, 95.0) == 7.0);
  CHECK(percentile({7.0}, 100.0) == 7.0);
}

TEST_CASE("Percentile: linear between ranks, like NumPy's default") {
  // rank = p / 100 * (n - 1). Values checked with numpy.percentile.
  const std::vector<double> five{15.0, 20.0, 35.0, 40.0, 50.0};
  CHECK(percentile(five, 40.0) == doctest::Approx(29.0)); // rank 1.6
  CHECK(percentile(five, 95.0) == doctest::Approx(48.0)); // rank 3.8
  CHECK(percentile({1.0, 2.0, 3.0, 4.0}, 95.0) ==
        doctest::Approx(3.85)); // rank 2.85
  // 20 frames of 1 ms and one of 30 ms: the median ignores the hitch, the
  // p95 is still 1 ms (the hitch is under 5% of frames), the max shows it.
  std::vector<double> frames(20, 1.0);
  frames.push_back(30.0);
  CHECK(percentile(frames, 50.0) == 1.0);
  CHECK(percentile(frames, 95.0) == 1.0);
  CHECK(percentile(frames, 100.0) == 30.0);
  // Ties are fine.
  CHECK(percentile({2.0, 2.0, 2.0, 5.0}, 50.0) == 2.0);
}

TEST_CASE("Percentile: never below the minimum or above the maximum, and "
          "never falls as p rises") {
  std::mt19937 random(7);
  std::uniform_real_distribution<double> value(0.0, 10.0);
  for (int trial = 0; trial < 50; ++trial) {
    std::vector<double> values(1 + trial % 13);
    for (double &v : values) {
      v = value(random);
    }
    const std::vector<double> copy = values;
    double last = -std::numeric_limits<double>::infinity();
    for (double p = 0.0; p <= 100.0; p += 2.5) {
      const double at = percentile(values, p);
      CHECK(at >= last);
      CHECK(at >= percentile(values, 0.0));
      CHECK(at <= percentile(values, 100.0));
      last = at;
    }
    CHECK(values == copy); // the caller's values aren't sorted in place
  }
}

TEST_CASE("Summary: frame percentiles, fps from total time, averages") {
  std::vector<rubblesim::BenchmarkSample> samples(4);
  const double frames[] = {0.001, 0.003, 0.002, 0.002}; // seconds
  for (std::size_t i = 0; i < samples.size(); ++i) {
    samples[i].frameSeconds = frames[i];
    samples[i].sections.simulationSeconds = 0.0005;
    samples[i].sections.broadphaseSeconds = 0.0001;
    samples[i].sections.contactSeconds = 0.0002;
    samples[i].sections.renderSeconds = frames[i] - 0.0005;
    samples[i].contacts = 10 * (i + 1); // 10, 20, 30, 40
    samples[i].candidatePairs = 100;
    samples[i].activeObjects = i; // 0..3
    samples[i].drawCalls = 50;
  }
  const rubblesim::BenchmarkSummary s = rubblesim::summarise(samples);
  CHECK(s.frames == 4);
  CHECK(s.meanFrameMs == doctest::Approx(2.0));
  // 4 frames in 8 ms is 500 fps. (Averaging each frame's own fps, 1000,
  // 333, 500 and 500, would claim 583.)
  CHECK(s.averageFps == doctest::Approx(500.0));
  CHECK(s.p50FrameMs == doctest::Approx(2.0));
  CHECK(s.p95FrameMs == doctest::Approx(2.85)); // rank 2.85 of 1, 2, 2, 3
  CHECK(s.maxFrameMs == doctest::Approx(3.0));
  CHECK(s.meanSimulationMs == doctest::Approx(0.5));
  CHECK(s.meanBroadphaseMs == doctest::Approx(0.1));
  CHECK(s.meanContactMs == doctest::Approx(0.2));
  CHECK(s.meanRenderMs == doctest::Approx(1.5));
  CHECK(s.meanContactPairs == doctest::Approx(25.0));
  CHECK(s.meanCandidates == doctest::Approx(100.0));
  CHECK(s.meanActive == doctest::Approx(1.5));
  CHECK(s.meanDrawCalls == doctest::Approx(50.0));

  const auto lines = rubblesim::describe(s);
  REQUIRE(lines.size() == 3);
  CHECK(lines[0] == "summary    4 frames: 500.0 fps; frame p50 2.000 ms, p95 "
                    "2.850 ms, max 3.000 ms");
  CHECK(lines[1] == "summary    average ms: simulation 0.500 (broadphase "
                    "0.100, contacts 0.200), render 1.500");
  CHECK(lines[2] == "summary    average work: 25.0 contact pairs, 100.0 "
                    "candidate pairs, 1.5 awake objects, 50.0 draw calls");
  CHECK_THROWS_AS(rubblesim::summarise({}), std::invalid_argument);
}
