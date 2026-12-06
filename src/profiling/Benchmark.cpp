#include "rubblesim/profiling/Benchmark.h"

namespace rubblesim {

void BenchmarkRecorder::record(const BenchmarkSample &sample) {
  if (dropped < warmup) {
    ++dropped;
    return;
  }
  kept.push_back(sample);
}

double BenchmarkRecorder::meanFrameSeconds() const {
  if (kept.empty()) {
    return 0.0;
  }
  double total = 0.0;
  for (const BenchmarkSample &sample : kept) {
    total += sample.frameSeconds;
  }
  return total / static_cast<double>(kept.size());
}

double BenchmarkRecorder::meanSimulationSeconds() const {
  if (kept.empty()) {
    return 0.0;
  }
  double total = 0.0;
  for (const BenchmarkSample &sample : kept) {
    total += sample.sections.simulationSeconds;
  }
  return total / static_cast<double>(kept.size());
}

} // namespace rubblesim
