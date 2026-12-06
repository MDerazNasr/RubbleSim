// P8.2: the benchmark keeps its samples and drops the warm-up.
#include "rubblesim/profiling/Benchmark.h"

#include <doctest/doctest.h>

using rubblesim::BenchmarkRecorder;
using rubblesim::BenchmarkSample;

namespace {

BenchmarkSample sample(std::uint64_t tick, double frame, double simulation) {
  BenchmarkSample s;
  s.tick = tick;
  s.frameSeconds = frame;
  s.sections.simulationSeconds = simulation;
  return s;
}

} // namespace

TEST_CASE("The warm-up is counted and dropped; the rest is kept in order") {
  BenchmarkRecorder recorder(3);
  // The warm-up ticks are slow: they mustn't reach the averages.
  recorder.record(sample(1, 9.0, 9.0));
  recorder.record(sample(2, 9.0, 9.0));
  recorder.record(sample(3, 9.0, 9.0));
  CHECK(recorder.samples().empty());
  CHECK(recorder.discarded() == 3);
  recorder.record(sample(4, 0.002, 0.001));
  recorder.record(sample(5, 0.004, 0.003));
  REQUIRE(recorder.samples().size() == 2);
  CHECK(recorder.samples()[0].tick == 4);
  CHECK(recorder.samples()[1].tick == 5);
  CHECK(recorder.discarded() == 3);
  CHECK(recorder.meanFrameSeconds() == doctest::Approx(0.003));
  CHECK(recorder.meanSimulationSeconds() == doctest::Approx(0.002));
}

TEST_CASE("No warm-up keeps everything; nothing kept averages to 0") {
  BenchmarkRecorder all(0);
  all.record(sample(1, 0.5, 0.25));
  CHECK(all.samples().size() == 1);
  CHECK(all.discarded() == 0);
  BenchmarkRecorder none(10);
  none.record(sample(1, 0.5, 0.25));
  CHECK(none.meanFrameSeconds() == 0.0);
  CHECK(none.meanSimulationSeconds() == 0.0);
}
