#include "rubblesim/sim/PathTimeline.h"

#include <cmath>
#include <cstdio>
#include <stdexcept>

namespace rubblesim {

PathTimeline::PathTimeline(double intervalSeconds) : step(intervalSeconds) {
  if (!(intervalSeconds > 0.0)) {
    throw std::invalid_argument("PathTimeline: the interval must be positive");
  }
}

bool PathTimeline::due(double timeSeconds) const {
  if (samples.empty()) {
    return true;
  }
  // The next multiple of the interval after the last sample, with a small
  // allowance: a time kept as a running sum of 1/120 s is 0.2499999... after
  // 30 ticks. (The world computes tick x timestep instead, which lands a hair
  // above; the allowance makes either work.)
  const double next =
      (std::floor(samples.back().seconds / step + 1e-6) + 1.0) * step;
  return timeSeconds >= next - 1e-6;
}

bool PathTimeline::record(double timeSeconds, const PathClearance &path) {
  if (!due(timeSeconds)) {
    return false;
  }
  samples.push_back({timeSeconds, static_cast<float>(path.freePercent()),
                     static_cast<float>(path.clearedPercent())});
  return true;
}

PathTimeline::Stretch PathTimeline::longestFlat(float tolerance) const {
  Stretch best;
  std::size_t begin = 0;
  for (std::size_t i = 1; i <= samples.size(); ++i) {
    const bool ends = i == samples.size() ||
                      std::abs(samples[i].freePercent -
                               samples[begin].freePercent) >= tolerance;
    if (!ends) {
      continue;
    }
    const double length = samples[i - 1].seconds - samples[begin].seconds;
    if (length > best.length()) {
      best = {samples[begin].seconds, samples[i - 1].seconds};
    }
    begin = i;
  }
  return best;
}

std::vector<std::string> PathTimeline::describe(double everySeconds) const {
  std::vector<std::string> lines;
  double next = 0.0;
  for (const Sample &sample : samples) {
    if (sample.seconds < next - 1e-6) {
      continue;
    }
    char line[96];
    std::snprintf(line, sizeof(line),
                  "over time  %4.1f s: %5.1f%% free, %5.1f%% cleared",
                  sample.seconds, static_cast<double>(sample.freePercent),
                  static_cast<double>(sample.clearedPercent));
    lines.emplace_back(line);
    next =
        (std::floor(sample.seconds / everySeconds + 1e-6) + 1.0) * everySeconds;
  }
  return lines;
}

} // namespace rubblesim
