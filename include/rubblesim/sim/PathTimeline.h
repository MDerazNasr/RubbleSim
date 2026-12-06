#pragma once

#include "rubblesim/sim/Occupancy.h"

#include <span>
#include <string>
#include <vector>

namespace rubblesim {

// How clear a path is over time (P7.13): a sample every `interval`
// seconds, so a jam shows as a flat stretch and a sudden shove as a jump.
class PathTimeline {
public:
  struct Sample {
    double seconds = 0.0;
    float freePercent = 0.0F;
    float clearedPercent = 0.0F;
  };

  explicit PathTimeline(double intervalSeconds = 0.25);

  // Whether a sample is due at this time: the first call always is, then
  // once each interval (the time has reached the next multiple).
  bool due(double timeSeconds) const;
  // Adds a sample if one is due; returns whether it did.
  bool record(double timeSeconds, const PathClearance &path);
  void clear() { samples.clear(); }

  std::span<const Sample> all() const { return samples; }
  double interval() const { return step; }

  // The longest run of samples whose free share changed by less than
  // `tolerance` percentage points from the run's first sample: where the
  // path stopped getting clearer (a jam, or done). Its start and end time;
  // zero length with fewer than two samples.
  struct Stretch {
    double fromSeconds = 0.0;
    double toSeconds = 0.0;
    double length() const { return toSeconds - fromSeconds; }
  };
  Stretch longestFlat(float tolerance = 0.5F) const;

  // The report: one line per `everySeconds` of samples, e.g. "over time  2.0
  // s: 80.7% free, 63.3% cleared".
  std::vector<std::string> describe(double everySeconds = 1.0) const;

private:
  double step;
  std::vector<Sample> samples;
};

} // namespace rubblesim
