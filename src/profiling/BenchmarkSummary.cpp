#include "rubblesim/profiling/BenchmarkSummary.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <stdexcept>

namespace rubblesim {

double percentile(std::vector<double> values, double p) {
  if (values.empty()) {
    throw std::invalid_argument("percentile of no values");
  }
  if (!(p >= 0.0 && p <= 100.0)) { // also refuses NaN
    throw std::invalid_argument("percentile must be from 0 to 100");
  }
  std::sort(values.begin(), values.end());
  const double rank = p / 100.0 * static_cast<double>(values.size() - 1);
  const auto below = static_cast<std::size_t>(std::floor(rank));
  const std::size_t above = std::min(below + 1, values.size() - 1);
  const double fraction = rank - static_cast<double>(below);
  return values[below] + (values[above] - values[below]) * fraction;
}

BenchmarkSummary summarise(std::span<const BenchmarkSample> samples) {
  if (samples.empty()) {
    throw std::invalid_argument("a benchmark summary needs samples");
  }
  BenchmarkSummary summary;
  summary.frames = samples.size();
  std::vector<double> frameMs;
  frameMs.reserve(samples.size());
  for (const BenchmarkSample &s : samples) {
    frameMs.push_back(s.frameSeconds * 1000.0);
    summary.meanSimulationMs += s.sections.simulationSeconds * 1000.0;
    summary.meanBroadphaseMs += s.sections.broadphaseSeconds * 1000.0;
    summary.meanContactMs += s.sections.contactSeconds * 1000.0;
    summary.meanRenderMs += s.sections.renderSeconds * 1000.0;
    summary.meanContactPairs += static_cast<double>(s.contacts);
    summary.meanCandidates += static_cast<double>(s.candidatePairs);
    summary.meanActive += static_cast<double>(s.activeObjects);
    summary.meanDrawCalls += static_cast<double>(s.drawCalls);
  }
  const double n = static_cast<double>(samples.size());
  for (double *mean : {&summary.meanSimulationMs, &summary.meanBroadphaseMs,
                       &summary.meanContactMs, &summary.meanRenderMs,
                       &summary.meanContactPairs, &summary.meanCandidates,
                       &summary.meanActive, &summary.meanDrawCalls}) {
    *mean /= n;
  }
  double total = 0.0;
  for (const double ms : frameMs) {
    total += ms;
  }
  summary.meanFrameMs = total / n;
  summary.averageFps = total > 0.0 ? 1000.0 * n / total : 0.0;
  summary.p50FrameMs = percentile(frameMs, 50.0);
  summary.p95FrameMs = percentile(frameMs, 95.0);
  summary.maxFrameMs = *std::max_element(frameMs.begin(), frameMs.end());
  return summary;
}

std::vector<std::string> describe(const BenchmarkSummary &s) {
  std::vector<std::string> lines;
  char line[200];
  std::snprintf(line, sizeof(line),
                "summary    %zu frames: %.1f fps; frame p50 %.3f ms, p95 "
                "%.3f ms, max %.3f ms",
                s.frames, s.averageFps, s.p50FrameMs, s.p95FrameMs,
                s.maxFrameMs);
  lines.emplace_back(line);
  std::snprintf(line, sizeof(line),
                "summary    average ms: simulation %.3f (broadphase %.3f, "
                "contacts %.3f), render %.3f",
                s.meanSimulationMs, s.meanBroadphaseMs, s.meanContactMs,
                s.meanRenderMs);
  lines.emplace_back(line);
  std::snprintf(line, sizeof(line),
                "summary    average work: %.1f contact pairs, %.1f candidate "
                "pairs, %.1f awake objects, %.1f draw calls",
                s.meanContactPairs, s.meanCandidates, s.meanActive,
                s.meanDrawCalls);
  lines.emplace_back(line);
  return lines;
}

} // namespace rubblesim
