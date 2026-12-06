#pragma once

#include "rubblesim/profiling/Benchmark.h"

#include <cstddef>
#include <span>
#include <string>
#include <vector>

namespace rubblesim {

// The p-th percentile of some values (P8.4), p from 0 to 100: the value
// below which p% of them fall. Between two values it interpolates
// linearly, the most common definition ("type 7"; NumPy's and
// spreadsheets' default), so results can be checked against other tools:
//
//   sort the values; rank = p / 100 * (n - 1);
//   the answer is sorted[floor(rank)], moved towards sorted[floor(rank) + 1]
//   by the fraction of rank.
//
// p = 0 is the minimum, p = 100 the maximum, p = 50 the median. Throws
// std::invalid_argument for no values or p outside 0 to 100. Takes the
// values by copy, because it sorts them.
double percentile(std::vector<double> values, double p);

// What a benchmark run comes to (P8.4). Times in milliseconds.
struct BenchmarkSummary {
  std::size_t frames = 0;
  double meanFrameMs = 0.0;
  // Frames per second over the whole run: frames / total time, i.e.
  // 1000 / meanFrameMs. (Not the mean of each frame's 1000 / ms, which
  // would overweight fast frames.)
  double averageFps = 0.0;
  double p50FrameMs = 0.0; // the typical frame
  double p95FrameMs = 0.0; // 1 frame in 20 is slower than this
  double maxFrameMs = 0.0; // the worst
  double meanSimulationMs = 0.0;
  double meanBroadphaseMs = 0.0;
  double meanContactMs = 0.0;
  double meanRenderMs = 0.0;
  double meanContactPairs = 0.0;
  double meanCandidates = 0.0;
  double meanActive = 0.0;
  double meanDrawCalls = 0.0;
};

// Throws std::invalid_argument for no samples.
BenchmarkSummary summarise(std::span<const BenchmarkSample> samples);

// The report's lines, e.g. "summary    1200 frames: 290.1 fps; frame p50
// 3.40 ms, p95 4.52 ms, max 6.33 ms".
std::vector<std::string> describe(const BenchmarkSummary &summary);

} // namespace rubblesim
